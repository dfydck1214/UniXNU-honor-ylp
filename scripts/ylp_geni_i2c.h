/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * Qualcomm QUPv3 GENI Serial Engine I2C Master (FIFO/PIO Polled Mode).
 * Targets SM8850 QUP1 SE6 (0x00A98000) for dual Awinic AW8693x haptics.
 * Pure freestanding C11 (-mgeneral-regs-only, zero FP/SIMD, zero static mutable state).
 */
#ifndef YLP_GENI_I2C_H
#define YLP_GENI_I2C_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Serial-engine register offsets from SE base (e.g. 0x00A98000) */
#define YLP_GENI_FORCE_DEFAULT_REG   0x020U
#define YLP_GENI_OUTPUT_CTRL         0x024U
#define YLP_GENI_CGC_CTRL            0x028U
#define YLP_GENI_STATUS              0x040U
#define YLP_GENI_SER_M_CLK_CFG       0x048U
#define YLP_GENI_IF_DISABLE_RO       0x064U
#define YLP_GENI_FW_REVISION_RO      0x068U
#define YLP_GENI_CLK_SEL             0x07CU
#define YLP_GENI_BYTE_GRAN           0x254U
#define YLP_GENI_DMA_MODE_EN         0x258U
#define YLP_GENI_TX_PACKING_CFG0     0x260U
#define YLP_GENI_TX_PACKING_CFG1     0x264U
#define YLP_GENI_I2C_TX_TRANS_LEN    0x26CU
#define YLP_GENI_I2C_RX_TRANS_LEN    0x270U
#define YLP_GENI_I2C_SCL_COUNTERS    0x278U
#define YLP_GENI_RX_PACKING_CFG0     0x284U
#define YLP_GENI_RX_PACKING_CFG1     0x288U
#define YLP_GENI_M_CMD0              0x600U
#define YLP_GENI_M_CMD_CTRL_REG      0x604U
#define YLP_GENI_M_IRQ_STATUS        0x610U
#define YLP_GENI_M_IRQ_EN            0x614U
#define YLP_GENI_M_IRQ_CLEAR         0x618U
#define YLP_GENI_S_IRQ_EN            0x644U
#define YLP_GENI_S_IRQ_CLEAR         0x648U
#define YLP_GENI_TX_FIFOn            0x700U
#define YLP_GENI_RX_FIFOn            0x780U
#define YLP_GENI_TX_FIFO_STATUS      0x800U
#define YLP_GENI_RX_FIFO_STATUS      0x804U
#define YLP_GENI_TX_WATERMARK_REG    0x80CU
#define YLP_GENI_RX_WATERMARK_REG    0x810U
#define YLP_GENI_RX_RFR_WATERMARK    0x814U
#define YLP_GENI_GSI_EVENT_EN        0xE18U
#define YLP_GENI_SE_IRQ_EN           0xE1CU
#define YLP_GENI_SE_HW_PARAM_0       0xE24U
#define YLP_GENI_SE_DMA_GEN_CFG      0xE30U

/* Protocol & common bitfields */
#define YLP_GENI_PROTO_I2C           3U
#define YLP_GENI_FW_PROTO_SHIFT      8U
#define YLP_GENI_FW_PROTO_MASK       0xFFU
#define YLP_GENI_FIFO_IF_DISABLE     (1U << 0)
#define YLP_GENI_FORCE_DEFAULT       (1U << 0)
#define YLP_GENI_DEFAULT_CGC_EN      0x7FU
#define YLP_GENI_DEFAULT_OUTPUT_CTRL 0x7FU
#define YLP_GENI_DMA_MODE_BIT        (1U << 0)
#define YLP_GENI_STATUS_M_ACTIVE     (1U << 0)
#define YLP_GENI_SER_CLK_EN          (1U << 0)
#define YLP_GENI_CLK_DIV_SHIFT       4U
#define YLP_GENI_TRANS_LEN_MAX       0xFFFFFFU

/* DMA general CGC bits (enabled in geni_se_init) */
#define YLP_GENI_DMA_CGC_ALL         ((1U << 0) | (1U << 1) | (1U << 2) | (1U << 3))

/* I2C M_CMD0 opcodes ([31:27]) and params ([26:0]) */
#define YLP_GENI_M_OPCODE_SHIFT      27U
#define YLP_GENI_I2C_OP_WRITE        1U
#define YLP_GENI_I2C_OP_READ         2U
#define YLP_GENI_I2C_OP_WRITE_READ   3U
#define YLP_GENI_I2C_OP_ADDR_ONLY    4U
#define YLP_GENI_I2C_OP_BUS_CLEAR    6U
#define YLP_GENI_I2C_OP_STOP_ON_BUS  7U

#define YLP_GENI_I2C_STOP_STRETCH    (1U << 2)
#define YLP_GENI_I2C_SLV_ADDR_SHIFT  9U

/* M_CMD_CTRL_REG bits */
#define YLP_GENI_M_CMD_ABORT         (1U << 1)
#define YLP_GENI_M_CMD_CANCEL        (1U << 2)

/* M_IRQ_STATUS / EN / CLEAR bits */
#define YLP_GENI_M_CMD_DONE          (1U << 0)
#define YLP_GENI_M_CMD_OVERRUN       (1U << 1)
#define YLP_GENI_M_ILLEGAL_CMD       (1U << 2)
#define YLP_GENI_M_CMD_FAILURE       (1U << 3)
#define YLP_GENI_M_CMD_CANCEL_DONE   (1U << 4)
#define YLP_GENI_M_CMD_ABORT_DONE    (1U << 5)
#define YLP_GENI_M_GP_IRQ_0_NACK     (1U << 9)
#define YLP_GENI_M_GP_IRQ_1_PROTO    (1U << 10)
#define YLP_GENI_M_GP_IRQ_3_ARBLOST  (1U << 12)
#define YLP_GENI_M_RX_FIFO_RD_ERR    (1U << 24)
#define YLP_GENI_M_RX_FIFO_WR_ERR    (1U << 25)
#define YLP_GENI_M_RX_FIFO_WM        (1U << 26)
#define YLP_GENI_M_RX_FIFO_LAST      (1U << 27)
#define YLP_GENI_M_TX_FIFO_RD_ERR    (1U << 28)
#define YLP_GENI_M_TX_FIFO_WR_ERR    (1U << 29)
#define YLP_GENI_M_TX_FIFO_WM        (1U << 30)

#define YLP_GENI_I2C_ERR_MASK ( \
	YLP_GENI_M_CMD_OVERRUN   | YLP_GENI_M_ILLEGAL_CMD   | YLP_GENI_M_CMD_FAILURE | \
	YLP_GENI_M_GP_IRQ_0_NACK | YLP_GENI_M_GP_IRQ_1_PROTO | YLP_GENI_M_GP_IRQ_3_ARBLOST | \
	YLP_GENI_M_RX_FIFO_RD_ERR | YLP_GENI_M_RX_FIFO_WR_ERR | \
	YLP_GENI_M_TX_FIFO_RD_ERR | YLP_GENI_M_TX_FIFO_WR_ERR)

#define YLP_GENI_I2C_IRQ_EN_MASK ( \
	YLP_GENI_M_CMD_DONE | YLP_GENI_M_CMD_CANCEL_DONE | YLP_GENI_M_CMD_ABORT_DONE | \
	YLP_GENI_I2C_ERR_MASK | YLP_GENI_M_RX_FIFO_WM | YLP_GENI_M_RX_FIFO_LAST | \
	YLP_GENI_M_TX_FIFO_WM)

/* RX FIFO status fields */
#define YLP_GENI_RX_LAST             (1U << 31)
#define YLP_GENI_RX_LAST_VALID_SHIFT 28U
#define YLP_GENI_RX_LAST_VALID_MASK  0x7U
#define YLP_GENI_RX_WC_MASK          0x1FFFFFFU
#define YLP_GENI_TX_WC_MASK          0xFFFFFFFU

/* 8-bit x 4 bytes/word, MSB-first on wire (matches Linux i2c-qcom-geni.c) */
#define YLP_GENI_I2C_PACK_CFG0       0x0007F8FEU
#define YLP_GENI_I2C_PACK_CFG1       0x000FFAFEU

/* Verified 19.2 MHz BI_TCXO bypass timing presets */
#define YLP_GENI_I2C_400K_CLK_SEL    0x0U
#define YLP_GENI_I2C_400K_SER_CLK    ((2U << YLP_GENI_CLK_DIV_SHIFT) | YLP_GENI_SER_CLK_EN) /* 0x21 */
#define YLP_GENI_I2C_400K_SCL_CNT    ((5U << 20) | (11U << 10) | 22U)                         /* 0x00502C16 */

#define YLP_GENI_I2C_100K_CLK_SEL    0x0U
#define YLP_GENI_I2C_100K_SER_CLK    ((7U << YLP_GENI_CLK_DIV_SHIFT) | YLP_GENI_SER_CLK_EN) /* 0x71 */
#define YLP_GENI_I2C_100K_SCL_CNT    ((10U << 20) | (11U << 10) | 26U)                        /* 0x00A02C1A */

/* Negative POSIX-compatible error codes */
#define YLP_I2C_ERR_IO               (-5)
#define YLP_I2C_ERR_NXIO             (-6)   /* NACK */
#define YLP_I2C_ERR_AGAIN            (-11)  /* Arbitration lost */
#define YLP_I2C_ERR_NODEV            (-19)
#define YLP_I2C_ERR_INVAL            (-22)
#define YLP_I2C_ERR_PROTO            (-71)
#define YLP_I2C_ERR_NOTSUP           (-95)
#define YLP_I2C_ERR_TIMEDOUT         (-110)

struct ylp_geni_i2c_ops {
	void     *ctx;
	uint32_t (*rd32)(void *ctx, uint32_t reg_off);
	void     (*wr32)(void *ctx, uint32_t reg_off, uint32_t val);
	void     (*delay_us)(void *ctx, uint32_t us);
};

struct ylp_geni_i2c_info {
	uint32_t fw_revision;
	uint32_t protocol;
	uint32_t if_disable;
	uint32_t hw_param0;
	uint32_t geni_status;
	uint32_t tx_fifo_depth;
	uint32_t fifo_width_bits;
	bool     fifo_disabled;
};

struct ylp_geni_i2c {
	struct ylp_geni_i2c_ops  ops;
	struct ylp_geni_i2c_info info;
	uint32_t bus_khz;           /* 400 (default) or 100 */
	uint32_t xfer_timeout_us;   /* default 25000 us (25 ms) */
	uint32_t poll_step_us;      /* default 10 us */
	bool     poll_only;         /* true: keep SE_IRQ_EN = 0 (GIC masked) */
	bool     allow_fifo_disabled;
	bool     initialized;
	/* Diagnostic counters & last failure snapshot */
	uint32_t xfer_count;
	uint32_t fail_count;
	uint32_t last_irq;
	uint32_t last_status;
	uint32_t last_txfs;
	uint32_t last_rxfs;
	int      last_err;
};

int ylp_geni_i2c_read_info(struct ylp_geni_i2c *g);
int ylp_geni_i2c_init(struct ylp_geni_i2c *g);
int ylp_geni_i2c_set_bus_khz(struct ylp_geni_i2c *g, uint32_t khz);

/* Core polled I2C transactions (7-bit slave address 0x00..0x7F). */
int ylp_geni_i2c_probe_addr(struct ylp_geni_i2c *g, uint8_t addr);
int ylp_geni_i2c_write(struct ylp_geni_i2c *g, uint8_t addr,
                        const uint8_t *tx, size_t tx_len);
int ylp_geni_i2c_read(struct ylp_geni_i2c *g, uint8_t addr,
                       uint8_t *rx, size_t rx_len);
int ylp_geni_i2c_write_read(struct ylp_geni_i2c *g, uint8_t addr,
                             const uint8_t *tx, size_t tx_len,
                             uint8_t *rx, size_t rx_len);

/* Stream [reg] + data[0..len-1] in a single I2C write without any temporary copy buffer. */
int ylp_geni_i2c_write_reg_burst(struct ylp_geni_i2c *g, uint8_t addr,
                                  uint8_t reg, const uint8_t *data, size_t len);
int ylp_geni_i2c_read_reg_burst(struct ylp_geni_i2c *g, uint8_t addr,
                                 uint8_t reg, uint8_t *data, size_t len);

/* Single-byte register helpers */
int ylp_geni_i2c_reg_write8(struct ylp_geni_i2c *g, uint8_t addr, uint8_t reg, uint8_t val);
int ylp_geni_i2c_reg_read8(struct ylp_geni_i2c *g, uint8_t addr, uint8_t reg, uint8_t *val_out);

#ifdef __cplusplus
}
#endif

#endif /* YLP_GENI_I2C_H */
