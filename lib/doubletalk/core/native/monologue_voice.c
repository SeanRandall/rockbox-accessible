#include "monologue_voice.h"

#include <string.h>

enum { HEADER_SIZE = 36, INSTRUCTION_SIZE = 8 };
static const uint8_t MAGIC[8] = {'L','M','V','2','2',0,1,0};

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t crc32_bytes(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xffffffffu;
    while (size--) {
        crc ^= *data++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc & 1));
    }
    return ~crc;
}

static size_t memory_read(void *context, uint32_t offset, void *output, size_t size)
{
    const monologue_voice *voice = (const monologue_voice *)context;
    if (!voice || offset > voice->size || size > voice->size - offset) return 0;
    memcpy(output, voice->data + offset, size);
    return size;
}

bool monologue_voice_open(monologue_voice *voice, const void *opaque, size_t size)
{
    if (!voice || !opaque || size < HEADER_SIZE) return false;
    memset(voice, 0, sizeof *voice);
    const uint8_t *data = (const uint8_t *)opaque;
    if (memcmp(data, MAGIC, sizeof MAGIC) || rd16(data + 8) != HEADER_SIZE)
        return false;
    uint16_t rate = rd16(data + 10), bits = rd16(data + 12);
    uint16_t phonemes = rd16(data + 14);
    uint32_t instructions = rd32(data + 16), pages = rd32(data + 20);
    uint32_t transition_bytes = rd32(data + 24), pcm_bytes = rd32(data + 28);
    uint32_t expected_crc = rd32(data + 32);
    if (rate != 22050 || bits != 16 || phonemes != 46 || !instructions || !pages)
        return false;
    if (transition_bytes != 2u * phonemes * phonemes * 2u) return false;
    size_t instruction_bytes = (size_t)instructions * INSTRUCTION_SIZE;
    size_t offset_bytes = ((size_t)pages + 1) * 4;
    size_t payload_bytes = (size_t)transition_bytes + instruction_bytes +
                           offset_bytes + pcm_bytes;
    if (payload_bytes > size - HEADER_SIZE || HEADER_SIZE + payload_bytes != size)
        return false;
    if (crc32_bytes(data + HEADER_SIZE, payload_bytes) != expected_crc)
        return false;

    const uint8_t *transitions = data + HEADER_SIZE;
    const uint8_t *records = transitions + transition_bytes;
    const uint8_t *offsets = records + instruction_bytes;
    const uint8_t *pcm = offsets + offset_bytes;
    if (rd32(offsets) != 0 || rd32(offsets + pages * 4) != pcm_bytes)
        return false;
    for (uint32_t page = 0; page < pages; ++page)
        if (rd32(offsets + page * 4) > rd32(offsets + (page + 1) * 4))
            return false;

    voice->data = data;
    voice->size = size;
    voice->sample_rate = rate;
    voice->sample_bits = bits;
    voice->phoneme_count = phonemes;
    voice->instruction_count = instructions;
    voice->page_count = pages;
    voice->transitions = transitions;
    voice->instructions = records;
    voice->page_offsets = offsets;
    voice->pcm_file_offset = (uint32_t)(pcm - data);
    voice->pcm_bytes = pcm_bytes;
    voice->read_at = memory_read;
    voice->read_context = voice;
    return true;
}

bool monologue_voice_open_stream(monologue_voice *voice,
                                 const void *header, size_t header_size,
                                 size_t total_size,
                                 size_t (*read_at)(void *, uint32_t, void *, size_t),
                                 void *context)
{
    if (!voice || !header || header_size != HEADER_SIZE || !read_at) return false;
    memset(voice, 0, sizeof *voice);
    const uint8_t *data = (const uint8_t *)header;
    if (memcmp(data, MAGIC, sizeof MAGIC) || rd16(data + 8) != HEADER_SIZE) return false;
    uint16_t rate = rd16(data + 10), bits = rd16(data + 12), phonemes = rd16(data + 14);
    uint32_t instructions = rd32(data + 16), pages = rd32(data + 20);
    uint32_t transition_bytes = rd32(data + 24), pcm_bytes = rd32(data + 28);
    uint32_t expected_crc = rd32(data + 32);
    if (rate != 22050 || bits != 16 || phonemes != 46 || !instructions || !pages ||
        transition_bytes != 2u * phonemes * phonemes * 2u) return false;
    size_t instruction_bytes = (size_t)instructions * INSTRUCTION_SIZE;
    size_t offset_bytes = ((size_t)pages + 1) * 4;
    size_t table_bytes = HEADER_SIZE + transition_bytes + instruction_bytes + offset_bytes;
    if (table_bytes + pcm_bytes != total_size) return false;
    const uint32_t transitions_offset = HEADER_SIZE;
    const uint32_t records_offset = transitions_offset + transition_bytes;
    const uint32_t offsets_offset = records_offset + (uint32_t)instruction_bytes;
    uint8_t pair[8];
    if (read_at(context, offsets_offset, pair, 4) != 4 || rd32(pair) != 0 ||
        read_at(context, offsets_offset + pages * 4, pair, 4) != 4 ||
        rd32(pair) != pcm_bytes) return false;
    for (uint32_t page = 0; page < pages; ++page) {
        if (read_at(context, offsets_offset + page * 4, pair, 8) != 8 ||
            rd32(pair) > rd32(pair + 4)) return false;
    }

    /* Validate the complete payload without retaining its 1.65 MB PCM tail. */
    uint32_t crc = 0xffffffffu;
    uint8_t block[1024];
    for (size_t offset = HEADER_SIZE; offset < total_size;) {
        size_t count = total_size - offset;
        if (count > sizeof block) count = sizeof block;
        if (read_at(context, (uint32_t)offset, block, count) != count) return false;
        const uint8_t *source = block;
        for (size_t i = 0; i < count; ++i) {
            crc ^= source[i];
            for (unsigned bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xedb88320u & (uint32_t)-(int32_t)(crc & 1));
        }
        offset += count;
    }
    if (~crc != expected_crc) return false;
    voice->data = NULL; voice->size = total_size;
    voice->sample_rate = rate; voice->sample_bits = bits;
    voice->phoneme_count = phonemes; voice->instruction_count = instructions;
    voice->page_count = pages; voice->transitions = NULL;
    voice->instructions = NULL; voice->page_offsets = NULL;
    voice->transitions_file_offset = transitions_offset;
    voice->instructions_file_offset = records_offset;
    voice->page_offsets_file_offset = offsets_offset;
    voice->pcm_file_offset = (uint32_t)table_bytes; voice->pcm_bytes = pcm_bytes;
    voice->read_at = read_at; voice->read_context = context;
    return true;
}

int32_t monologue_voice_transition(const monologue_voice *voice, unsigned phase,
                                   unsigned left, unsigned right)
{
    if (!voice || phase > 1 || left >= voice->phoneme_count ||
        right >= voice->phoneme_count) return -1;
    size_t cell = ((size_t)phase * voice->phoneme_count + left) *
                  voice->phoneme_count + right;
    uint8_t bytes[2];
    const uint8_t *source = voice->transitions ? voice->transitions + cell * 2 : bytes;
    if (!voice->transitions && (!voice->read_at ||
        voice->read_at(voice->read_context, voice->transitions_file_offset + cell * 2,
                       bytes, sizeof bytes) != sizeof bytes)) return -1;
    uint16_t value = rd16(source);
    return value == 0xffff ? -1 : value;
}

bool monologue_voice_instruction(const monologue_voice *voice, uint32_t index,
                                 monologue_instruction *instruction)
{
    if (!voice || !instruction || index >= voice->instruction_count) return false;
    uint8_t record_buffer[INSTRUCTION_SIZE];
    const uint8_t *record = voice->instructions ?
        voice->instructions + index * INSTRUCTION_SIZE : record_buffer;
    if (!voice->instructions && (!voice->read_at ||
        voice->read_at(voice->read_context,
                       voice->instructions_file_offset + index * INSTRUCTION_SIZE,
                       record_buffer, sizeof record_buffer) != sizeof record_buffer)) return false;
    uint16_t page = rd16(record + 4), offset = rd16(record + 6);
    uint16_t length = rd16(record + 2);
    if (page >= voice->page_count) return false;
    uint8_t page_buffer[8];
    const uint8_t *page_data = voice->page_offsets ?
        voice->page_offsets + page * 4 : page_buffer;
    if (!voice->page_offsets && (!voice->read_at ||
        voice->read_at(voice->read_context, voice->page_offsets_file_offset + page * 4,
                       page_buffer, sizeof page_buffer) != sizeof page_buffer)) return false;
    uint32_t page_start = rd32(page_data);
    uint32_t page_end = rd32(page_data + 4);
    if ((uint32_t)offset + length > page_end - page_start) return false;
    instruction->flags = record[0];
    instruction->chain_flags = record[1];
    instruction->byte_length = length;
    instruction->page = page;
    instruction->byte_offset = offset;
    instruction->pcm_offset = page_start + offset;
    return true;
}

bool monologue_voice_read_pcm(const monologue_voice *voice,
                              const monologue_instruction *instruction,
                              void *output, size_t capacity)
{
    if (!voice || !instruction || !output || !voice->read_at ||
        instruction->byte_length > capacity ||
        instruction->pcm_offset > voice->pcm_bytes ||
        instruction->byte_length > voice->pcm_bytes - instruction->pcm_offset) return false;
    return voice->read_at(voice->read_context,
                          voice->pcm_file_offset + instruction->pcm_offset,
                          output, instruction->byte_length) == instruction->byte_length;
}
