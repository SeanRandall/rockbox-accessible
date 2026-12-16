#include "monologue_renderer.h"

#include <string.h>

static const uint8_t DT_TO_MONO[42] = {
     0,  1,  2,  4,  5,  6,  8,  9, 10, 11, 12, 13, 14, 15,
    16, 20, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 44,
};

static bool emit_chain(const monologue_voice *voice, unsigned phase,
                       unsigned left, unsigned right, int16_t *output,
                       size_t capacity, size_t *position)
{
    int32_t start = monologue_voice_transition(voice, phase, left, right);
    if (start < 0) return true;
    for (uint32_t index = (uint32_t)start; index < voice->instruction_count; ++index) {
        monologue_instruction instruction;
        if (!monologue_voice_instruction(voice, index, &instruction) ||
            (instruction.byte_length & 1) || instruction.byte_length > 1024) return false;
        uint8_t pcm[1024];
        if (!monologue_voice_read_pcm(voice, &instruction, pcm, sizeof pcm)) return false;
        size_t samples = instruction.byte_length / 2;
        if (*position + samples > capacity) return false;
        for (size_t sample = 0; sample < samples; ++sample) {
            const uint8_t *source = pcm + sample * 2;
            output[(*position)++] = (int16_t)(source[0] | (uint16_t)source[1] << 8);
        }
        if (instruction.chain_flags & 0x01) return true;
    }
    return false;
}

void monologue_render_init(monologue_render_state *state)
{
    if (state) memset(state, 0, sizeof *state);
}

static bool emit_phone(const monologue_voice *voice, uint8_t code,
                       monologue_render_state *state, int16_t *output,
                       size_t capacity, size_t *position)
{
    uint8_t current = DT_TO_MONO[code];
    if (!state->active) {
        if (!emit_chain(voice, 0, 45, current, output, capacity, position))
            return false;
        state->active = true;
    } else {
        unsigned left = DT_TO_MONO[state->prior_code] - 1;
        if (!emit_chain(voice, 0, left, current, output, capacity, position) ||
            !emit_chain(voice, 1, left, current, output, capacity, position))
            return false;
    }
    state->prior_code = code;
    return true;
}

bool monologue_render_bytecode_raw(const monologue_voice *voice,
                                   const uint8_t *bytecode, size_t length,
                                   bool final,
                                   monologue_render_state *state,
                                   int16_t *output, size_t capacity,
                                   size_t *written)
{
    if (!voice || !bytecode || !state || !output || !written) return false;
    size_t position = 0;
    for (size_t index = 0; index < length;) {
        uint8_t code = bytecode[index++];
        if (code < 0x2a) {
            if (code && !emit_phone(voice, code, state, output, capacity, &position))
                return false;
        } else if (code == 0x64) {
            if (index < length) ++index;
        } else if (code > 0x57 || code < 0x38) {
            if (index < length) {
                int candidate = (int)bytecode[index] - 0x37;
                if (candidate <= 0 && candidate > -10) ++index;
            }
        } else if (code == 0x54 || code == 0x55 || code == 0x56) {
            if (index < length) ++index;
        }
    }
    if (final && state->active) {
        unsigned left = DT_TO_MONO[state->prior_code] - 1;
        if (!emit_chain(voice, 0, left, 0, output, capacity, &position) ||
            !emit_chain(voice, 1, left, 0, output, capacity, &position))
            return false;
        state->active = false;
    }
    *written = position;
    return true;
}
