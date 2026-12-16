#ifndef MONOLOGUE_SCHEDULED_H
#define MONOLOGUE_SCHEDULED_H

#include "monologue_voice.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t prior_phone, rate_control, pitch_control, pitch_step;
    uint8_t requested_pitch, live_pitch, target_pitch, pending_pitch;
    uint8_t pitch_delta, pitch_bias, force_pitch, duration_active;
    uint8_t pitch_scale_percent, rate_percent, voice_bank;
    uint16_t duration_counter, rate_table_offset;
    int16_t continuity_sample;
    bool have_output;
} monologue_schedule_state;

void monologue_schedule_init(monologue_schedule_state *state);
bool monologue_render_scheduled(const monologue_voice *voice,
                                const uint8_t *doubletalk_rom,
                                const uint8_t *bytecode, size_t length,
                                bool final, monologue_schedule_state *state,
                                int16_t *output, size_t capacity,
                                size_t *written);

#ifdef __cplusplus
}
#endif
#endif
