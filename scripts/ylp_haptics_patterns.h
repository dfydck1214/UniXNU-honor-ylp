/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * Lenovo Legion Y700 Ylp Haptics Pattern Library, Command Parser, Stereo Balance,
 * and Thermal Duty-Cycle Budget Guard.
 *
 * Safety invariants (matching EldenHapticsPatterns):
 *   - <= 4 steps per sequence
 *   - 5..45 ms active duration per step
 *   - <= 90 ms total active drive per sequence
 *   - <= 350 ms total wall time per sequence
 *   - <= 4 RAM waveform loops per step
 *   - Sliding window thermal budget: <= 250 ms active per 1000 ms, >= 15 ms cooldown
 *
 * Pure freestanding C11 (-mgeneral-regs-only, zero FP/SIMD, zero static mutable state).
 */
#ifndef YLP_HAPTICS_PATTERNS_H
#define YLP_HAPTICS_PATTERNS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define YLP_HAPT_MAX_STEPS            4U
#define YLP_HAPT_STEP_MIN_MS          5U
#define YLP_HAPT_STEP_MAX_MS          45U
#define YLP_HAPT_SEQ_MAX_ACTIVE_MS    90U
#define YLP_HAPT_SEQ_MAX_WALL_MS      350U
#define YLP_HAPT_MAX_RAM_LOOPS        4U
#define YLP_HAPT_MAX_DRV1_LVL         0x7FU
#define YLP_HAPT_MIN_DRV1_LVL         0x10U

#define YLP_HAPT_BUDGET_WINDOW_MS     1000ULL
#define YLP_HAPT_BUDGET_MAX_ACTIVE_MS 250U
#define YLP_HAPT_BUDGET_COOLDOWN_MS   15ULL
#define YLP_HAPT_BUDGET_SLOTS         16U

#define YLP_HAPT_PAT_CH_LEFT          (1U << 0)
#define YLP_HAPT_PAT_CH_RIGHT         (1U << 1)
#define YLP_HAPT_PAT_CH_BOTH          (YLP_HAPT_PAT_CH_LEFT | YLP_HAPT_PAT_CH_RIGHT)

enum ylp_haptic_pattern {
	YLP_HAPTIC_NONE           = 0,
	YLP_HAPTIC_SELECTION      = 1,
	YLP_HAPTIC_IMPACT_LIGHT   = 2,
	YLP_HAPTIC_IMPACT_MEDIUM  = 3,
	YLP_HAPTIC_IMPACT_HEAVY   = 4,
	YLP_HAPTIC_IMPACT_RIGID   = 5,
	YLP_HAPTIC_IMPACT_SOFT    = 6,
	YLP_HAPTIC_NOTIFY_SUCCESS = 7,
	YLP_HAPTIC_NOTIFY_WARNING = 8,
	YLP_HAPTIC_NOTIFY_ERROR   = 9,
	YLP_HAPTIC_LEFT           = 10,
	YLP_HAPTIC_RIGHT          = 11,
	YLP_HAPTIC_SWEEP          = 12,
	YLP_HAPTIC_CUSTOM         = 13
};

enum ylp_haptics_play_mode {
	YLP_HAPT_PLAY_AUTO_CONT  = 0, /* Default: CONT resonance-tracked playback */
	YLP_HAPT_PLAY_PREFER_RAM = 1, /* Prefer 170.2 Hz SRAM waveform when ram_loaded */
	YLP_HAPT_PLAY_FORCE_CONT = 2  /* Always force CONT mode */
};

enum ylp_haptics_cmd_kind {
	YLP_HAPT_CMD_INVALID   = 0,
	YLP_HAPT_CMD_STATUS    = 1,
	YLP_HAPT_CMD_PATTERN   = 2,
	YLP_HAPT_CMD_STOP      = 3,
	YLP_HAPT_CMD_SET_PLAY  = 4,
	YLP_HAPT_CMD_SET_BAL   = 5,
	YLP_HAPT_CMD_SELFTEST  = 6
};

struct ylp_haptics_step {
	uint8_t  ch_mask;      /* YLP_HAPT_PAT_CH_LEFT | RIGHT */
	uint8_t  drv1_lvl;     /* 0x10..0x7F for CONT mode */
	uint8_t  ram_gain;     /* 0x10..0xFF for RAM mode */
	uint8_t  ram_loops;    /* 1..4 cycles (5.875 ms each) */
	uint16_t duration_ms;  /* 5..45 ms */
	uint16_t gap_after_ms; /* Pause after this step before next step */
};

struct ylp_haptics_seq {
	enum ylp_haptic_pattern pattern;
	uint8_t                  step_count;
	uint16_t                 total_active_ms;
	uint16_t                 total_wall_ms;
	struct ylp_haptics_step steps[YLP_HAPT_MAX_STEPS];
};

struct ylp_haptics_parsed_cmd {
	enum ylp_haptics_cmd_kind kind;
	struct ylp_haptics_seq    seq;
	enum ylp_haptics_play_mode play_mode;
	int8_t                     balance; /* -100 (left) .. 0 (center) .. +100 (right) */
};

struct ylp_haptics_budget_entry {
	uint64_t end_ms;
	uint16_t active_ms;
};

struct ylp_haptics_budget {
	struct ylp_haptics_budget_entry hist[YLP_HAPT_BUDGET_SLOTS];
	uint32_t head;
	uint32_t count;
	uint64_t last_end_ms;
	bool     has_played;
	uint32_t allowed_count;
	uint32_t throttled_count;
};

/* Build and sanitize one of the 12 built-in semantic patterns */
bool ylp_haptics_build_pattern(enum ylp_haptic_pattern pat, struct ylp_haptics_seq *out);

/* Build and clamp a custom single-step sequence (ch_mask=0 defaults to BOTH) */
bool ylp_haptics_build_custom(uint32_t drv1_lvl, uint32_t duration_ms, uint8_t ch_mask,
                               struct ylp_haptics_seq *out);

/* Map an Apple AudioServices SystemSoundID (e.g. 1519/1520/1521/1104/4095) to a pattern */
enum ylp_haptic_pattern ylp_haptics_map_syssound(uint32_t sound_id);

/* Enforce all hard sequence safety limits in place (steps, duration, active_ms, wall_ms, loops) */
void ylp_haptics_sanitize_seq(struct ylp_haptics_seq *seq);

/* Apply stereo balance (-100..+100) to a base amplitude without floating point */
void ylp_haptics_apply_balance(uint8_t base_lvl, int8_t balance, uint8_t ch_mask,
                                uint8_t *left_out, uint8_t *right_out);

/* Parse a console or sysctl command string (e.g. "light", "play:medium", "sys:1520",
 * "custom:0x70:20", "play:1", "bal:-50", "stop", "test", "l", "r", "lr", "sweep") */
bool ylp_haptics_parse_cmd(const char *cmd, struct ylp_haptics_parsed_cmd *out);

/* Thermal sliding-window duty-cycle budget guard */
void     ylp_haptics_budget_init(struct ylp_haptics_budget *b);
uint32_t ylp_haptics_budget_used_ms(const struct ylp_haptics_budget *b, uint64_t now_ms);
bool     ylp_haptics_budget_try_consume(struct ylp_haptics_budget *b, uint64_t now_ms,
                                         uint16_t active_ms, uint16_t wall_ms);

const char *ylp_haptics_pattern_name(enum ylp_haptic_pattern pat);

#ifdef __cplusplus
}
#endif

#endif /* YLP_HAPTICS_PATTERNS_H */
