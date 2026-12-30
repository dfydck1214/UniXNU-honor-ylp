/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * Lenovo Legion Y700 Ylp (TB324ZC / SM8850 qcom,canoe v2) Haptics Hardware Layer.
 * Wires SM8850 GCC Wrap1 SE6 clocks (via shared GCC+0x52008 CAS arbiter),
 * TLMM GPIO 56/57 (I2C6 SDA/SCL with I2C_PULL BIT 13) + GPIO 216/215 (L/R Reset
 * with mandatory EGPIO_ENABLE BIT 12), QUP1 SE6 GENI I2C6 (0x00A98000 @ 400 kHz),
 * and dual Awinic AW8693x actuators (0x5A left, 0x5B right).
 *
 * Pure freestanding C11 (-mgeneral-regs-only, zero FP/SIMD, zero static mutable state).
 */
#ifndef YLP_HAPTICS_HW_H
#define YLP_HAPTICS_HW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ylp_aw86937.h"
#include "ylp_gcc_arbiter.h"
#include "ylp_geni_i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Verified SM8850 physical MMIO bases (canoe_v2.dts + gcc-canoe.ko + pinctrl-canoe.ko) */
#define YLP_HAPT_GCC_PA              0x00100000ULL
#define YLP_HAPT_GCC_SIZE            0x00060000U
#define YLP_HAPT_SE_PA               0x00A98000ULL /* QUPv3 Wrap1 SE6 (i2c@a98000) */
#define YLP_HAPT_SE_SIZE             0x00004000U
#define YLP_HAPT_TLMM_PA             0x0F100000ULL /* Verified SM8850 tile; NEVER 0x0F000000 */
#define YLP_HAPT_TLMM_PIN_STRIDE     0x00001000U

/* Verified SM8850 TLMM GPIO numbers (dtbo_35_ylp.dts fragment@20/21 + pinctrl-canoe.ko) */
#define YLP_HAPT_GPIO_SDA            56U           /* qup1_se6_l0, mux=1, I2C_PULL */
#define YLP_HAPT_GPIO_SCL            57U           /* qup1_se6_l1, mux=1, I2C_PULL */
#define YLP_HAPT_GPIO_RST_L          216U          /* 0x5A Left Reset, eGPIO (BIT 12) */
#define YLP_HAPT_GPIO_RST_R          215U          /* 0x5B Right Reset, eGPIO (BIT 12) */
#define YLP_HAPT_GPIO_IRQ_L          99U           /* Unused in poll mode */
#define YLP_HAPT_GPIO_IRQ_R          95U           /* Unused in poll mode */

/* TLMM per-pin register offsets & bits */
#define YLP_HAPT_TLMM_CTL_OFF        0x00U
#define YLP_HAPT_TLMM_IO_OFF         0x04U
#define YLP_HAPT_TLMM_PULL_NONE      0U
#define YLP_HAPT_TLMM_PULL_DOWN      1U
#define YLP_HAPT_TLMM_PULL_UP        3U
#define YLP_HAPT_TLMM_DRV_2MA        0U
#define YLP_HAPT_TLMM_OE_BIT         (1U << 9)
#define YLP_HAPT_TLMM_EGPIO_PRESENT  (1U << 11)
#define YLP_HAPT_TLMM_EGPIO_ENABLE   (1U << 12)
#define YLP_HAPT_TLMM_I2C_PULL_BIT   (1U << 13)
#define YLP_HAPT_TLMM_IO_OUT_BIT     (1U << 1)

/* Verified SM8850 GCC QUP1 SE6 clock registers (gcc-canoe.ko) */
#define YLP_HAPT_GCC_CBCR_M_AXI      0x23140U      /* vote BIT(20), HWCG BIT(1) */
#define YLP_HAPT_GCC_CBCR_S_AHB      0x23144U      /* vote BIT(21), HWCG BIT(1) */
#define YLP_HAPT_GCC_CBCR_CORE       0x23148U      /* vote BIT(19) */
#define YLP_HAPT_GCC_CBCR_CORE_2X    0x2315CU      /* vote BIT(18) */
#define YLP_HAPT_GCC_CBCR_SE6        0x18644U      /* vote BIT(28) */
#define YLP_HAPT_GCC_RCG_CMD         0x18654U      /* CMD_RCGR (BIT 0 = UPDATE) */
#define YLP_HAPT_GCC_RCG_CFG         0x18658U      /* CFG_RCGR (0 = 19.2 MHz bi_tcxo bypass) */

#define YLP_HAPT_GCC_CBCR_CLK_OFF    (1U << 31)
#define YLP_HAPT_GCC_CBCR_HW_CTL     (1U << 1)
#define YLP_HAPT_GCC_RCG_UPDATE      (1U << 0)

/* Ready channel bitmask */
#define YLP_HAPT_CH_LEFT             (1U << 0)
#define YLP_HAPT_CH_RIGHT            (1U << 1)
#define YLP_HAPT_CH_BOTH             (YLP_HAPT_CH_LEFT | YLP_HAPT_CH_RIGHT)

/* Register window callbacks for a single MMIO region */
struct ylp_hapt_reg_io {
	void     *ctx;
	uint32_t (*rd32)(void *ctx, uint32_t off);
	void     (*wr32)(void *ctx, uint32_t off, uint32_t val);
};

struct ylp_hapt_saved_pin {
	uint32_t ctl;
	uint32_t io;
	bool     valid;
};

struct ylp_haptics_hw_ops {
	struct ylp_hapt_reg_io gcc;
	struct ylp_hapt_reg_io se6;
	struct ylp_hapt_reg_io tlmm_sda;   /* GPIO 56 (0x0F138000) */
	struct ylp_hapt_reg_io tlmm_scl;   /* GPIO 57 (0x0F139000) */
	struct ylp_hapt_reg_io tlmm_rst_l; /* GPIO 216 (0x0F1D8000) */
	struct ylp_hapt_reg_io tlmm_rst_r; /* GPIO 215 (0x0F1D7000) */
	void (*delay_us)(void *ctx, uint32_t us);
	void *delay_ctx;
	volatile uint32_t *gcc_owner_word;  /* NULL -> global ylp_gcc_52008_owner */
};

struct ylp_haptics_hw {
	struct ylp_haptics_hw_ops ops;
	struct ylp_geni_i2c       i2c;
	struct ylp_aw86937        left;    /* 0x5A */
	struct ylp_aw86937        right;   /* 0x5B */

	uint32_t saved_gcc_52008;
	uint32_t saved_rcg_cfg;
	bool     clocks_enabled;
	bool     pins_configured;
	bool     read_only;

	struct ylp_hapt_saved_pin saved_sda;
	struct ylp_hapt_saved_pin saved_scl;
	struct ylp_hapt_saved_pin saved_rst_l;
	struct ylp_hapt_saved_pin saved_rst_r;

	uint8_t  ready_mask; /* YLP_HAPT_CH_LEFT | YLP_HAPT_CH_RIGHT */
	int      last_err;
};

/* Pure TLMM pin configuration builders (host-testable) */
uint32_t ylp_haptics_tlmm_build_i2c_cfg(uint32_t before_ctl, uint32_t func);
uint32_t ylp_haptics_tlmm_build_rst_cfg(uint32_t before_ctl);

/* Step-by-step and full hardware lifecycle */
void ylp_haptics_hw_init_struct(struct ylp_haptics_hw *hw, const struct ylp_haptics_hw_ops *ops);
int  ylp_haptics_hw_enable_clocks(struct ylp_haptics_hw *hw);
void ylp_haptics_hw_release_clocks(struct ylp_haptics_hw *hw);
int  ylp_haptics_hw_configure_pins(struct ylp_haptics_hw *hw, bool reset_pulse);
void ylp_haptics_hw_restore_pins(struct ylp_haptics_hw *hw);

/* Full bring-up (read_only=true for ylp-haptics=1 probe; read_only=false for ylp-haptics=2 active). */
int  ylp_haptics_hw_bringup(struct ylp_haptics_hw *hw, bool read_only);
void ylp_haptics_hw_teardown(struct ylp_haptics_hw *hw);

/* Phase-aligned dual-motor actuation helpers (arm both -> back-to-back GO -> stop both) */
int  ylp_haptics_hw_play_cont(struct ylp_haptics_hw *hw, uint8_t ch_mask,
                               uint8_t l_drv1, uint8_t r_drv1, uint32_t duration_ms);
int  ylp_haptics_hw_play_ram(struct ylp_haptics_hw *hw, uint8_t ch_mask,
                              uint8_t l_gain, uint8_t r_gain, uint8_t loops, uint32_t wait_ms);
int  ylp_haptics_hw_stop_all(struct ylp_haptics_hw *hw);

#ifdef __cplusplus
}
#endif

#endif /* YLP_HAPTICS_HW_H */
