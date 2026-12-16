#ifndef MONOLOGUE_VOICE_H
#define MONOLOGUE_VOICE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const uint8_t *data;
    size_t size;
    uint16_t sample_rate;
    uint16_t sample_bits;
    uint16_t phoneme_count;
    uint32_t instruction_count;
    uint32_t page_count;
    const uint8_t *transitions;
    const uint8_t *instructions;
    const uint8_t *page_offsets;
    uint32_t transitions_file_offset;
    uint32_t instructions_file_offset;
    uint32_t page_offsets_file_offset;
    uint32_t pcm_file_offset;
    uint32_t pcm_bytes;
    size_t (*read_at)(void *context, uint32_t offset, void *data, size_t size);
    void *read_context;
} monologue_voice;

typedef struct {
    uint8_t flags;
    uint8_t chain_flags;
    uint16_t byte_length;
    uint16_t page;
    uint16_t byte_offset;
    uint32_t pcm_offset;
} monologue_instruction;

bool monologue_voice_open(monologue_voice *voice, const void *data, size_t size);
bool monologue_voice_open_stream(monologue_voice *voice,
                                 const void *header, size_t header_size,
                                 size_t total_size,
                                 size_t (*read_at)(void *, uint32_t, void *, size_t),
                                 void *context);
int32_t monologue_voice_transition(const monologue_voice *voice, unsigned phase,
                                   unsigned left, unsigned right);
bool monologue_voice_instruction(const monologue_voice *voice, uint32_t index,
                                 monologue_instruction *instruction);
bool monologue_voice_read_pcm(const monologue_voice *voice,
                              const monologue_instruction *instruction,
                              void *output, size_t capacity);

#ifdef __cplusplus
}
#endif
#endif
