#ifndef MONOLOGUE_RENDERER_H
#define MONOLOGUE_RENDERER_H

#include "monologue_voice.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t prior_code;
    bool active;
} monologue_render_state;

void monologue_render_init(monologue_render_state *state);

/* Chain-selection proof renderer. It interprets DoubleTalk's phoneme/control
 * bytecode and emits the selected native 22 kHz PCM records. Pitch, duration
 * repetition and continuity ramps are deliberately the next layer. */
bool monologue_render_bytecode_raw(const monologue_voice *voice,
                                   const uint8_t *bytecode, size_t length,
                                   bool final,
                                   monologue_render_state *state,
                                   int16_t *output, size_t capacity,
                                   size_t *written);

#ifdef __cplusplus
}
#endif
#endif
