/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * Awinic AW8693x (AW86937 / AW86938) High-Voltage LRA Haptic Driver Core.
 * Register addresses, bitfields, analog trims, 8.5 V boost cap, and 2-step STOP
 * verified bit-for-bit against Lenovo Legion Y700 Ylp (TB324ZC) stock haptic.ko
 * and dtbo_35_ylp.dts (fragment@21: haptic_hv_l@5A, haptic_hv_r@5B).
 *
 * Pure freestanding C11 (-mgeneral-regs-only, zero FP/SIMD, zero static mutable state).
 */
#ifndef YLP_AW86937_H
#define YLP_AW86937_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ylp_geni_i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

/* I2C 7-bit addresses on SM8850 QUP1 SE6 (i2c@a98000) */
#define YLP_AW86937_ADDR_LEFT          0x5AU
#define YLP_AW86937_ADDR_RIGHT         0x5BU

/* Verified AW8693x Chip IDs (CHIPIDH << 8 | CHIPIDL) */
#define YLP_AW86936_CHIP_ID            0x9360U
#define YLP_AW86937_CHIP_ID            0x9370U
#define YLP_AW86938_CHIP_ID            0x9380U

/* Register Map (verified against TB324ZC stock haptic.ko) */
#define YLP_AW_REG_SRST                0x00U
#define YLP_AW_REG_SYSST               0x01U
#define YLP_AW_REG_SYSINT              0x02U
#define YLP_AW_REG_SYSINTM             0x03U
#define YLP_AW_REG_PLAYCFG1            0x06U
#define YLP_AW_REG_PLAYCFG2            0x07U
#define YLP_AW_REG_PLAYCFG3            0x08U
#define YLP_AW_REG_PLAYCFG4            0x09U
#define YLP_AW_REG_WAVCFG1             0x0AU
#define YLP_AW_REG_WAVCFG2             0x0BU
#define YLP_AW_REG_WAVCFG9             0x12U
#define YLP_AW_REG_CONTCFG1            0x18U
#define YLP_AW_REG_CONTCFG2            0x19U
#define YLP_AW_REG_CONTCFG5            0x1CU
#define YLP_AW_REG_CONTCFG6            0x1DU
#define YLP_AW_REG_CONTCFG7            0x1EU
#define YLP_AW_REG_CONTCFG8            0x1FU
#define YLP_AW_REG_CONTCFG9            0x20U
#define YLP_AW_REG_CONTCFG10           0x21U
#define YLP_AW_REG_CONTCFG11           0x22U
#define YLP_AW_REG_RTPCFG1             0x2DU
#define YLP_AW_REG_RTPCFG2             0x2EU
#define YLP_AW_REG_GLBRD5              0x3FU
#define YLP_AW_REG_RAMADDRH            0x40U
#define YLP_AW_REG_RAMADDRL            0x41U
#define YLP_AW_REG_RAMDATA             0x42U
#define YLP_AW_REG_SYSCTRL3            0x45U
#define YLP_AW_REG_SYSCTRL4            0x46U
#define YLP_AW_REG_SYSCTRL5            0x47U
#define YLP_AW_REG_VBATCTRL            0x4CU
#define YLP_AW_REG_DETCFG1             0x4DU
#define YLP_AW_REG_DETCFG2             0x4EU
#define YLP_AW_REG_UVLOCFG             0x56U
#define YLP_AW_REG_CHIPIDH             0x57U
#define YLP_AW_REG_CHIPIDL             0x58U
#define YLP_AW_REG_REVID               0x59U
#define YLP_AW_REG_TMCFG               0x5EU
#define YLP_AW_REG_ANACFG10            0x6FU
#define YLP_AW_REG_ANACFG11            0x70U
#define YLP_AW_REG_ANACFG13            0x72U
#define YLP_AW_REG_ANACFG18            0x77U
#define YLP_AW_REG_ANACFG24            0x7DU

/* Register Values & Bitfields */
#define YLP_AW_SRST_VALUE              0xAAU

/* SYSINT (0x02) bits verified in TB324ZC haptic.ko aw8693x_get_irq_state */
#define YLP_AW_SYSINT_DONEI            (1U << 0)
#define YLP_AW_SYSINT_OTI              (1U << 1)
#define YLP_AW_SYSINT_OCDI             (1U << 2)
#define YLP_AW_SYSINT_FF_AEI           (1U << 3)
#define YLP_AW_SYSINT_FF_AFI           (1U << 4)
#define YLP_AW_SYSINT_UVLI             (1U << 5)
#define YLP_AW_SYSINT_BST_OVPI         (1U << 6)
#define YLP_AW_SYSINT_BST_SCPI         (1U << 7)
#define YLP_AW_SYSINT_FAULT_MASK       ( \
	YLP_AW_SYSINT_BST_SCPI | YLP_AW_SYSINT_BST_OVPI | YLP_AW_SYSINT_UVLI | \
	YLP_AW_SYSINT_OCDI     | YLP_AW_SYSINT_OTI) /* 0xE6 */

/* PLAYCFG1 (0x06): Hard 8.5 V boost safety cap */
#define YLP_AW_PLAYCFG1_BST_MODE_BIT   (1U << 5) /* 0=bypass, 1=boost */
#define YLP_AW_PLAYCFG1_VREF_MASK      0x1FU
#define YLP_AW_BST_VOL_MIN_MV          6000U
#define YLP_AW_BST_VOL_MAX_MV          8500U     /* HARD CAP: NEVER > 8500 mV! */
#define YLP_AW_BST_VREF_MIN            0x05U     /* 6000 mV */
#define YLP_AW_BST_VREF_MAX            0x0FU     /* 8500 mV HARD CAP */

/* PLAYCFG3 (0x08) */
#define YLP_AW_PLAYCFG3_MODE_MASK      0x03U
#define YLP_AW_PLAYCFG3_MODE_RAM       0x00U
#define YLP_AW_PLAYCFG3_MODE_RTP       0x01U
#define YLP_AW_PLAYCFG3_MODE_CONT      0x02U
#define YLP_AW_PLAYCFG3_MODE_STOP      0x03U
#define YLP_AW_PLAYCFG3_BRK_EN         (1U << 2) /* 1 in CONT, 0 in RAM */
#define YLP_AW_PLAYCFG3_AUTO_BST       (1U << 4) /* verified in aw8693x_auto_bst_enable */

/* PLAYCFG4 (0x09) */
#define YLP_AW_PLAYCFG4_GO             0x01U
#define YLP_AW_PLAYCFG4_STOP           0x02U

/* CONTCFG defaults from dtbo_35_ylp.dts (f0_pre = 170.0 Hz) */
#define YLP_AW_CONTCFG2_F0_170HZ       0x8DU     /* 24000 / 141 = 170.2 Hz */
#define YLP_AW_CONTCFG5_BRK_GAIN       0x08U
#define YLP_AW_CONTCFG6_TRACK_EN       (1U << 7)
#define YLP_AW_CONTCFG6_DRV1_MAX       0x7FU
#define YLP_AW_CONTCFG8_DRV1_TIME      0x04U
#define YLP_AW_CONTCFG9_DRV2_TIME_MAX  0xFFU
#define YLP_AW_CONTCFG10_BRK_TIME      0x04U
#define YLP_AW_CONTCFG11_TRACK_MARGIN  0x0FU

/* GLBRD5 (0x3F) */
#define YLP_AW_GLBRD5_STATE_MASK       0x0FU
#define YLP_AW_GLBRD5_STANDBY          0x00U

/* SYSCTRL3 (0x45) & SYSCTRL4 (0x46) */
#define YLP_AW_SYSCTRL3_EN_RAMINIT     (1U << 2)
#define YLP_AW_SYSCTRL3_STANDBY        (1U << 5)
#define YLP_AW_SYSCTRL4_GAIN_BYPASS    (1U << 0)
#define YLP_AW_SYSCTRL4_WAVDAT_24K     0x40U

/* VBATCTRL (0x4C), DETCFG1 (0x4D), DETCFG2 (0x4E) */
#define YLP_AW_VBATCTRL_HW_MODE        (1U << 6)
#define YLP_AW_DETCFG1_VBAT_4P2V       0x30U
#define YLP_AW_DETCFG2_D2S_GAIN        0x02U

/* Analog trim unlock key & verified values */
#define YLP_AW_TMCFG_UNLOCK            0x7DU
#define YLP_AW_TMCFG_LOCK              0x00U
#define YLP_AW_ANACFG10_VAL            0x1CU
#define YLP_AW_ANACFG11_VAL            0x0EU
#define YLP_AW_ANACFG13_VAL            0x03U
#define YLP_AW_ANACFG18_VAL            0x80U
#define YLP_AW_ANACFG24_VAL            0x41U

/* Inline 170.2 Hz resonant SRAM waveform layout (0x0800..0x0891) */
#define YLP_AW_RAM_BASE_ADDR           0x0800U
#define YLP_AW_RAM_WAVEFORM_LEN        146U
#define YLP_AW_RAM_MAX_LOOPS           4U

/* Error codes */
#define YLP_AW_ERR_IO                  (-5)
#define YLP_AW_ERR_NODEV               (-19)
#define YLP_AW_ERR_INVAL               (-22)
#define YLP_AW_ERR_ILSEQ               (-84)  /* SRAM verify or boost-cap verify mismatch */
#define YLP_AW_ERR_TIMEDOUT            (-110)

struct ylp_aw86937 {
	struct ylp_geni_i2c *bus;
	void (*delay_us)(void *ctx, uint32_t us);
	void *delay_ctx;
	uint8_t  addr;
	uint16_t chip_id;
	uint8_t  rev_id;
	uint8_t  last_glbrd5;
	uint8_t  last_sysint;
	uint8_t  last_fault;
	uint8_t  boost_vref;
	bool     present;
	bool     initialized;
	bool     ram_loaded;
	uint32_t fault_count;
	uint32_t play_count;
};

/* Pure helpers */
bool    ylp_aw86937_chip_id_valid(uint16_t chip_id);
uint8_t ylp_aw86937_mv_to_vref(uint32_t mv);
const uint8_t *ylp_aw86937_get_ram_waveform(size_t *len_out);

/* Device lifecycle & safety operations */
void ylp_aw86937_setup(struct ylp_aw86937 *dev, struct ylp_geni_i2c *bus, uint8_t addr,
                        void (*delay_us)(void *ctx, uint32_t us), void *delay_ctx);

/* Read-only probe (no register writes): checks CHIPIDH/L, REVID, GLBRD5, PLAYCFG1. */
int ylp_aw86937_probe(struct ylp_aw86937 *dev);

/* Full initialization: soft reset, analog trim unlock/lock, DTBO defaults, 8.5 V boost cap. */
int ylp_aw86937_init(struct ylp_aw86937 *dev);

/* Enforce and readback-verify boost voltage <= 8500 mV (PLAYCFG1[4:0] <= 0x0F). */
int ylp_aw86937_set_boost_mv(struct ylp_aw86937 *dev, uint32_t mv);
int ylp_aw86937_verify_boost_cap(struct ylp_aw86937 *dev);

/* Load 146-byte 170.2 Hz waveform into SRAM 0x0800..0x0891 and readback-verify every byte.
 * Guarantees EN_RAMINIT is cleared on all exit paths. */
int ylp_aw86937_load_ram(struct ylp_aw86937 *dev);

/* Mandatory 2-step STOP (PLAYCFG3[1:0]=3 -> PLAYCFG4=1) + GLBRD5 standby poll + boost off. */
int ylp_aw86937_stop(struct ylp_aw86937 *dev);

/* Read SYSINT; if any fault bit in 0xE6 is set, record fault, execute stop(), return -EIO. */
int ylp_aw86937_check_faults(struct ylp_aw86937 *dev, uint8_t *sysint_out);

/* Split arm + go API for phase-aligned dual-motor playback (<0.1 ms skew between L & R). */
int ylp_aw86937_cont_arm(struct ylp_aw86937 *dev, uint8_t drv1_lvl, uint8_t drv2_lvl,
                          uint8_t drv1_time, uint8_t drv2_time);
int ylp_aw86937_ram_arm(struct ylp_aw86937 *dev, uint8_t gain, uint8_t loops);
int ylp_aw86937_go(struct ylp_aw86937 *dev);

#ifdef __cplusplus
}
#endif

#endif /* YLP_AW86937_H */
