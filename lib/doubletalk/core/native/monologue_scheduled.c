#include "monologue_scheduled.h"

#include <string.h>
#ifdef MONOLOGUE_DIAGNOSTICS
#include <stdio.h>
#define MONO_FAIL(...) do { fprintf(stderr, __VA_ARGS__); return false; } while (0)
static unsigned diag_seen, diag_emitted, diag_omitted;
#else
#define MONO_FAIL(...) return false
#endif

enum { RATE_TABLE = 0x48da, NOMINAL_BLOCK_BYTES = 432,
       BASE_PITCH_SPACING = 32, RECORD_BUFFER_BYTES = 1024 };

static const uint8_t DT_TO_MONO[42] = {
     0,  1,  2,  4,  5,  6,  8,  9, 10, 11, 12, 13, 14, 15,
    16, 20, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 44,
};
static const uint8_t CADENCE_BY_RATE[10] = {43,48,54,55,56,59,58,59,61,61};

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)p[1] << 8); }
static int clamp_int(int value, int low, int high)
{ return value < low ? low : value > high ? high : value; }

void monologue_schedule_init(monologue_schedule_state *state)
{
    if (!state) return;
    memset(state, 0, sizeof *state);
    state->rate_control = 5; state->pitch_control = 5; state->pitch_step = 5;
    state->requested_pitch = state->live_pitch = state->target_pitch = 20;
    state->force_pitch = 1; state->pitch_scale_percent = 100;
    state->rate_percent = 100;
}

static uint16_t rate_period(const uint8_t *rom, monologue_schedule_state *s,
                            uint8_t flags)
{
    int index = (int8_t)s->rate_control;
    if (flags & 0x80) index += (int8_t)s->pitch_bias;
    else index -= (int8_t)s->pitch_control - 5;
    index += (int8_t)s->pitch_delta + 8;
    index = clamp_int(index, 0, 22); s->rate_table_offset = (uint16_t)(index * 2);
    uint16_t period = rd16(rom + RATE_TABLE + s->rate_table_offset);
    if (s->rate_percent != 100 && index >= 10) {
        uint16_t minimum = 0xffff;
        for (int i = 10; i <= 22; ++i) {
            uint16_t candidate = rd16(rom + RATE_TABLE + i * 2);
            if (candidate < minimum) minimum = candidate;
        }
        uint32_t scaled = (uint32_t)period * s->rate_percent / 100u;
        period = (uint16_t)(scaled < minimum ? minimum : scaled);
    }
    return period;
}

static bool duration_allows(const uint8_t *rom, monologue_schedule_state *s,
                            uint8_t flags, bool chain_first,
                            uint16_t record_bytes, uint8_t *repeat_count)
{
    bool timed = (flags & 0x80) || (!(flags & 0x01) && !chain_first);
    if (!timed) return true;
    int rate = clamp_int((int8_t)s->rate_control, 0, 9);
    unsigned cadence = CADENCE_BY_RATE[rate];
    /* rate_period() already applies host rate boost to the duration budget.
     * Scaling cadence as well compounded an 80% boost to roughly 64% and
     * removed indispensable transition records at rates 8/9. */
    unsigned product = cadence * record_bytes;
    unsigned charge = product / NOMINAL_BLOCK_BYTES;
    unsigned remainder = product % NOMINAL_BLOCK_BYTES;
    if (remainder > NOMINAL_BLOCK_BYTES / 2 ||
        (remainder == NOMINAL_BLOCK_BYTES / 2 && (charge & 1))) ++charge;
    if (!charge) charge = 1;
    s->duration_counter = (uint16_t)(s->duration_counter - charge);
    if ((int16_t)s->duration_counter > 0) return true;
    s->duration_counter = (uint16_t)(s->duration_counter + rate_period(rom, s, flags));
    if (s->rate_table_offset < 16) { ++*repeat_count; return true; }
    --*repeat_count;
    return *repeat_count != 0;
}

static bool append_samples(monologue_schedule_state *s, const uint8_t *pcm,
                           size_t bytes, int pitch_adjust, bool voiced,
                           int16_t *output, size_t capacity, size_t *position)
{
    size_t samples = bytes / 2, trim = 0, lead = 0;
    if (pitch_adjust < 0) {
        trim = (size_t)-pitch_adjust;
        if (trim > samples / 3) trim = samples / 3;
    } else if (pitch_adjust > 0 && samples) lead = (size_t)pitch_adjust;
    (void)voiced;
    if (*position + lead + samples - trim > capacity)
        MONO_FAIL("output full position=%u need=%u capacity=%u\n",
                  (unsigned)*position, (unsigned)(lead + samples - trim), (unsigned)capacity);
    int16_t first = samples ? (int16_t)rd16(pcm) : 0;
    size_t record_start = *position;
    for (size_t i = 0; i < lead; ++i) output[(*position)++] = first;
    for (size_t i = trim; i < samples; ++i)
        output[(*position)++] = (int16_t)rd16(pcm + i * 2);
    if (s->have_output && *position > record_start) {
        int difference = (int)s->continuity_sample - output[record_start];
        if (difference > 256 || difference < -256) {
            size_t span = *position - record_start;
            if (span > 32) span = 32;
            for (size_t i = 0; i < span; ++i) {
                int value = output[record_start + i] +
                    difference * (int)(span - i) / (int)span;
                output[record_start + i] = (int16_t)clamp_int(value, -32768, 32767);
            }
        }
    }
    if (*position) { s->continuity_sample = output[*position - 1]; s->have_output = true; }
    return true;
}

static bool emit_chain(const monologue_voice *voice, const uint8_t *rom,
                       unsigned phase, unsigned left, unsigned right,
                       monologue_schedule_state *s, int16_t *output,
                       size_t capacity, size_t *position)
{
    int32_t start = monologue_voice_transition(voice, phase, left, right);
    if (start < 0) return true;
    bool chain_first = true;
    for (uint32_t index = (uint32_t)start; index < voice->instruction_count; ++index) {
#ifdef MONOLOGUE_DIAGNOSTICS
        ++diag_seen;
#endif
        monologue_instruction instruction; uint8_t pcm[RECORD_BUFFER_BYTES];
        if (!monologue_voice_instruction(voice, index, &instruction))
            MONO_FAIL("instruction %u invalid\n", (unsigned)index);
        if ((instruction.byte_length & 1) || instruction.byte_length > sizeof pcm)
            MONO_FAIL("instruction %u length %u invalid\n", (unsigned)index, instruction.byte_length);
        if (!monologue_voice_read_pcm(voice, &instruction, pcm, sizeof pcm))
            MONO_FAIL("instruction %u PCM read failed offset=%u length=%u\n",
                      (unsigned)index, (unsigned)instruction.pcm_offset, instruction.byte_length);
        uint8_t flags = instruction.flags;
        if (!(flags & 0x80) && s->duration_active != 1) {
            s->duration_counter = rate_period(rom, s, flags); s->duration_active = 1;
        }
        uint8_t repeat_count = 1;
        for (unsigned pass = 1; repeat_count && pass <= 32; ++pass) {
            int pitch_adjust = 0;
            if (flags & 0x80) {
                int difference = (int8_t)(s->target_pitch - s->live_pitch);
                if (difference) {
                    int step = difference >> 4; if (!step && difference > 0) step = 1;
                    s->live_pitch = (uint8_t)(s->live_pitch + step);
                }
                int delta = (int8_t)s->live_pitch - 20;
                int64_t numerator = (int64_t)delta * 125 * 22050 *
                                    s->pitch_scale_percent;
                const int64_t denominator = (int64_t)10504 * 10000;
                pitch_adjust = (int)((numerator +
                    (numerator >= 0 ? denominator / 2 : -denominator / 2)) /
                    denominator) + BASE_PITCH_SPACING;
            }
            bool allowed = duration_allows(rom, s, flags, chain_first,
                                           instruction.byte_length, &repeat_count);
            if (!allowed) {
#ifdef MONOLOGUE_DIAGNOSTICS
                ++diag_omitted;
#endif
                break;
            }
            if ((flags & 0x80) || !(flags & 0x01) || pass == 1)
                if (!append_samples(s, pcm, instruction.byte_length,
                                    pitch_adjust, (flags & 0x80) != 0,
                                    output, capacity, position)) return false;
#ifdef MONOLOGUE_DIAGNOSTICS
            ++diag_emitted;
#endif
            if (flags & 0x01) break;
            if (instruction.chain_flags & 0x01) break;
            --repeat_count;
        }
        chain_first = false;
        if (instruction.chain_flags & 0x01) return true;
    }
    MONO_FAIL("unterminated chain start=%u phase=%u left=%u right=%u\n",
              (unsigned)start, phase, left, right);
}

static bool emit_phone(const monologue_voice *voice, const uint8_t *rom,
                       uint8_t code, monologue_schedule_state *s,
                       int16_t *output, size_t capacity, size_t *position)
{
    uint8_t current = DT_TO_MONO[code];
    unsigned left = s->prior_phone ? DT_TO_MONO[s->prior_phone] - 1 : 45;
    if (!emit_chain(voice, rom, 0, left, current, s, output, capacity, position)) return false;
    s->target_pitch = s->requested_pitch;
    if (s->force_pitch == 1) { s->live_pitch = s->requested_pitch; s->force_pitch = 0; }
    s->pitch_bias = (uint8_t)((int8_t)s->requested_pitch * 2 / 19);
    s->pitch_delta = s->pending_pitch; s->pending_pitch = 0;
    s->duration_counter = rate_period(rom, s, 0x80); s->duration_active = 0;
    if (s->prior_phone &&
        !emit_chain(voice, rom, 1, left, current, s, output, capacity, position)) return false;
    s->prior_phone = code;
    return true;
}

bool monologue_render_scheduled(const monologue_voice *voice,
                                const uint8_t *rom, const uint8_t *bytecode,
                                size_t length, bool final,
                                monologue_schedule_state *s, int16_t *output,
                                size_t capacity, size_t *written)
{
    if (!voice || !rom || !bytecode || !s || !output || !written) return false;
    size_t position = 0;
    for (size_t index = 0; index < length;) {
        uint8_t code = bytecode[index++];
        if (code < 0x2a) {
            if (code || s->prior_phone) {
                if (!emit_phone(voice, rom, code, s, output, capacity, &position)) return false;
            } else {
                size_t hold = (voice->sample_rate * 14u + 500u) / 1000u;
                if (position + hold > capacity) return false;
                memset(output + position, 0, hold * sizeof *output); position += hold;
                s->continuity_sample = 0; s->have_output = true;
            }
        } else if (code == 0x64) {
            if (index < length) ++index;
        } else if (code > 0x57) {
            int value = -5;
            if (index < length) { int candidate = bytecode[index] - 0x37;
                if (candidate <= 0 && candidate > -10) { value = candidate; ++index; } }
            s->pending_pitch = (uint8_t)(code == 0x58 ? -value : value);
        } else if (code < 0x38) {
            int value = (code - 0x32) * 10;
            if (index < length) { int digit = bytecode[index] - 0x37;
                if (digit <= 0 && digit > -10) { value += digit; ++index; } }
            s->requested_pitch = (uint8_t)(value + 20);
            s->pitch_scale_percent = value + 20 < 0 ? 55 : 100;
            if (!s->prior_phone) s->live_pitch = s->requested_pitch;
        } else if (code < 0x40) {
            int pitch = (int8_t)s->requested_pitch;
            pitch += (code == 0x38 ? -1 : 1) * s->pitch_step * 2;
            s->requested_pitch = (uint8_t)clamp_int(pitch, -60, 80);
        } else if (code < 0x4a) s->rate_control = code - 0x40;
        else if (code < 0x54) s->voice_bank = code - 0x4a;
        else if (code == 0x54 || code == 0x55 || code == 0x56) {
            if (index < length) ++index;
        } else if (code == 0x57) s->force_pitch = 1;
    }
    if (final && s->prior_phone) {
        unsigned left = DT_TO_MONO[s->prior_phone] - 1;
        if (!emit_chain(voice, rom, 0, left, 0, s, output, capacity, &position) ||
            !emit_chain(voice, rom, 1, left, 0, s, output, capacity, &position)) return false;
        s->prior_phone = 0;
    }
    *written = position;
#ifdef MONOLOGUE_DIAGNOSTICS
    fprintf(stderr, "seen=%u emitted=%u omitted=%u\n", diag_seen, diag_emitted, diag_omitted);
#endif
    return true;
}
