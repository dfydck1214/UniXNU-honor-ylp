/* SPDX-License-Identifier: BSD-2-Clause-Patent
 * SM8850 DWC3 High-Speed USB CDC-ACM protocol, descriptors, EP0 control state machine,
 * 64 KiB lock-free log ring buffer, DWC3 TRB builder, and SMMU bypass slot planner.
 * Pure freestanding C: shared identically between XNU kernel and ASan+UBSan host tests. */
#ifndef YLP_USB_CDC_PROTO_H
#define YLP_USB_CDC_PROTO_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* --- 16 KiB Lock-Free SPSC/Atomic Log Ring Buffer --- */
#define YLP_USB_LOG_RING_SIZE   16384U
#define YLP_USB_LOG_RING_MASK   (YLP_USB_LOG_RING_SIZE - 1U)

struct ylp_log_ring {
	uint32_t head;     /* monotonic write counter (producer) */
	uint32_t tail;     /* monotonic read counter (consumer) */
	uint32_t dropped;  /* bytes overwritten when ring full */
	uint8_t  buf[YLP_USB_LOG_RING_SIZE];
};

void     ylp_log_ring_init(struct ylp_log_ring *r);
size_t   ylp_log_ring_write(struct ylp_log_ring *r, const void *data, size_t len);
size_t   ylp_log_ring_read(struct ylp_log_ring *r, void *dst, size_t max_len);
size_t   ylp_log_ring_available(const struct ylp_log_ring *r);

/* --- USB 2.0 / CDC-ACM 1.1 Constants & Descriptors --- */
#define YLP_USB_VID             0x1D6BU /* Linux Foundation / standard debug gadget */
#define YLP_USB_PID             0x0104U /* Multifunction / CDC-ACM Serial Console */

#define YLP_USB_EP0_OUT_PHYS    0U
#define YLP_USB_EP0_IN_PHYS     1U
#define YLP_USB_EP_INT_IN_PHYS  3U      /* EP 0x81: CDC Notification Interrupt IN */
#define YLP_USB_EP_BLK_OUT_PHYS 4U      /* EP 0x02: CDC Data Bulk OUT */
#define YLP_USB_EP_BLK_IN_PHYS  5U      /* EP 0x82: CDC Data Bulk IN */

#define YLP_USB_EP_INT_IN_ADDR  0x81U
#define YLP_USB_EP_BLK_OUT_ADDR 0x02U
#define YLP_USB_EP_BLK_IN_ADDR  0x82U

#define YLP_USB_DEV_DESC_LEN    18U
#define YLP_USB_QUAL_DESC_LEN   10U
#define YLP_USB_CFG_DESC_LEN    67U

/* Standard USB Requests */
#define USB_REQ_GET_STATUS        0x00U
#define USB_REQ_CLEAR_FEATURE     0x01U
#define USB_REQ_SET_FEATURE       0x03U
#define USB_REQ_SET_ADDRESS       0x05U
#define USB_REQ_GET_DESCRIPTOR    0x06U
#define USB_REQ_GET_CONFIGURATION 0x08U
#define USB_REQ_SET_CONFIGURATION 0x09U
#define USB_REQ_GET_INTERFACE     0x0AU
#define USB_REQ_SET_INTERFACE     0x0BU

/* USB Descriptor Types */
#define USB_DT_DEVICE             0x01U
#define USB_DT_CONFIG             0x02U
#define USB_DT_STRING             0x03U
#define USB_DT_DEVICE_QUALIFIER   0x06U
#define USB_DT_OTHER_SPEED_CONFIG 0x07U

/* CDC-ACM Class Requests */
#define CDC_REQ_SET_LINE_CODING        0x20U
#define CDC_REQ_GET_LINE_CODING        0x21U
#define CDC_REQ_SET_CONTROL_LINE_STATE 0x22U
#define CDC_REQ_SEND_BREAK             0x23U

struct ylp_usb_setup_pkt {
	uint8_t  bmRequestType;
	uint8_t  bRequest;
	uint16_t wValue;
	uint16_t wIndex;
	uint16_t wLength;
};

struct ylp_cdc_line_coding {
	uint32_t dwDTERate;   /* default 115200 */
	uint8_t  bCharFormat; /* 0 = 1 stop bit */
	uint8_t  bParityType; /* 0 = None */
	uint8_t  bDataBits;   /* 8 */
};

enum ylp_ep0_action {
	YLP_EP0_STALL        = 0,
	YLP_EP0_STATUS_IN    = 1, /* 2-stage: ZLP Status2 on EP0 IN */
	YLP_EP0_DATA_IN      = 2, /* 3-stage IN: send resp_len bytes on EP0 IN, then Status3 on EP0 OUT */
	YLP_EP0_DATA_OUT     = 3, /* 3-stage OUT: receive expect_out_len bytes on EP0 OUT, then Status3 on EP0 IN */
};

struct ylp_usb_cdc_state {
	uint8_t  high_speed;       /* 1 = HS (512B bulk), 0 = FS (64B bulk) */
	uint8_t  address;
	uint8_t  configured;
	uint8_t  dtr;
	uint8_t  rts;
	uint8_t  pending_out_req;  /* e.g. CDC_REQ_SET_LINE_CODING */
	uint16_t pending_out_len;
	struct ylp_cdc_line_coding line_coding;
	/* Side-effect flags raised by ylp_usb_cdc_handle_setup() */
	uint8_t  set_addr_pending;
	uint8_t  set_cfg_changed;
	uint8_t  dtr_rose;
};

struct ylp_ep0_result {
	enum ylp_ep0_action action;
	uint16_t             length;
	uint8_t              data[128];
};

void     ylp_usb_cdc_state_init(struct ylp_usb_cdc_state *st);
void     ylp_usb_cdc_state_reset(struct ylp_usb_cdc_state *st);
void     ylp_usb_parse_setup(const uint8_t raw[8], struct ylp_usb_setup_pkt *out);
void     ylp_usb_cdc_get_device_desc(uint8_t out[YLP_USB_DEV_DESC_LEN]);
void     ylp_usb_cdc_get_config_desc(bool high_speed, uint8_t desc_type,
                                      uint8_t out[YLP_USB_CFG_DESC_LEN]);
void     ylp_usb_cdc_get_qualifier_desc(uint8_t out[YLP_USB_QUAL_DESC_LEN]);
size_t   ylp_usb_cdc_get_string_desc(uint8_t index, uint8_t *out, size_t max_len);

void     ylp_usb_cdc_handle_setup(struct ylp_usb_cdc_state *st,
                                   const struct ylp_usb_setup_pkt *req,
                                   struct ylp_ep0_result *res);
bool     ylp_usb_cdc_handle_data_out(struct ylp_usb_cdc_state *st,
                                      const uint8_t *buf, size_t len);

/* --- DWC3 TRB Layout & Builder (16-byte aligned hardware descriptor) --- */
#define DWC3_TRB_CTRL_HWO        (1U << 0)
#define DWC3_TRB_CTRL_LST        (1U << 1)
#define DWC3_TRB_CTRL_CHN        (1U << 2)
#define DWC3_TRB_CTRL_CSP        (1U << 3)
#define DWC3_TRB_CTRL_TRBCTL(n)  (((uint32_t)(n) & 0x3FU) << 4)
#define DWC3_TRB_CTRL_ISP_IMI    (1U << 10)
#define DWC3_TRB_CTRL_IOC        (1U << 11)

#define DWC3_TRBCTL_NORMAL       1U
#define DWC3_TRBCTL_CTRL_SETUP   2U
#define DWC3_TRBCTL_CTRL_STATUS2 3U
#define DWC3_TRBCTL_CTRL_STATUS3 4U
#define DWC3_TRBCTL_CTRL_DATA    5U

struct ylp_dwc3_trb {
	uint32_t bpl;
	uint32_t bph;
	uint32_t size;
	uint32_t ctrl;
};

void     ylp_dwc3_trb_fill(struct ylp_dwc3_trb *trb, uint64_t dma_addr,
                            uint32_t len, uint32_t trbctl, uint32_t extra_flags);

/* --- SM8850 apps-smmu@15000000 Pure Bypass Slot Planner (mirrors ylp_ufs / QUP4 SID=0x523) --- */
struct ylp_smmu_plan {
	bool     ok;
	bool     reuse;
	uint32_t slot;
	uint32_t bank;
};

/* Finds an independent free (SMR slot, CB bank) or cleanly reusable bypass entry for `sid`
 * without disturbing any pre-existing UFS or QUP4 (SID=0x523) SMMU mappings. */
struct ylp_smmu_plan ylp_smmu_plan_bypass_slot(uint32_t sid,
                                                 const uint32_t *smr_table,
                                                 const uint32_t *s2cr_table,
                                                 uint32_t smr_count,
                                                 const uint32_t *cb_sctlr,
                                                 uint32_t bank_count);

/* --- COM4 Interactive Console Command Parser (single-char + line-buffered + strict BOOTFB!) --- */
enum ylp_usb_cmd_kind {
	YLP_CMD_NONE        = 0,
	YLP_CMD_HEARTBEAT   = 1, /* h */
	YLP_CMD_TOUCH_DUMP  = 2, /* t */
	YLP_CMD_REGS        = 3, /* r */
	YLP_CMD_MATRIX      = 4, /* m */
	YLP_CMD_RECAL       = 5, /* c */
	YLP_CMD_HELP        = 6, /* ? */
	YLP_CMD_SET_THRESH  = 7, /* e <press> <rel> */
	YLP_CMD_SET_AXES    = 8, /* a <swap> <invx> <invy> */
	YLP_CMD_BOOTFB      = 9,  /* strict "BOOTFB!" + CR/LF */
	YLP_CMD_GPU_STATUS  = 10, /* g + CR/LF: dump GPU status + drain trace */
	YLP_CMD_GPU_STEP    = 11, /* g0..g8 or g <0..8>: step Adreno 840v2 to S<n> */
	YLP_CMD_GPU_TRACE   = 12, /* gl + CR/LF: drain GPU bring-up trace ring */
	YLP_CMD_GPU_PROFILE = 13, /* gp <0|1> + CR/LF: set profile (0=design, 1=annibale) */
	YLP_CMD_INVALID     = 14,
	YLP_CMD_SET_TE_PHASE = 15, /* p <phase_us>: tune hardware TE present phase */
	YLP_CMD_BOOTOS       = 16, /* strict "BOOTOS!" + CR/LF: clear PMK8850 0x7148 reason=0 & reboot to Android */
	YLP_CMD_SET_BACKLIGHT = 17, /* bl <0..4095>: RM693A0 AMOLED DSI0 DCS 0x51 brightness probe */
	YLP_CMD_HW_PROBE      = 18, /* probe: read-only SM8850 full-subsystem probe (SOCCP/DPU/SMMU/BT/WiFi/Audio) */
	YLP_CMD_CPUFREQ       = 19, /* f or f <0|1|2>: pure CPU/SCMI diag + live silicon MHz (ZERO DPU touch!) */
	YLP_CMD_DISP_DIAG     = 20, /* disp: pure software display/format/retire/TE stats (ZERO DPU MMIO!) */
	YLP_CMD_BOOT_LOG      = 21, /* log: dump sticky 16 KiB early-boot ylp: driver log */
	YLP_CMD_SET_EDGE      = 22, /* edge <0..100>: live-tune bottom FromEdgeTip px (0=off for Dock test!) */
	YLP_CMD_WIFI          = 23, /* wifi / 0|1|2|3|scan: WCN7860 status/quiesce/Stage1/Stage2a/Stage2b/scan */
	YLP_CMD_VIB           = 24, /* vib / 'vib <pattern|l|r|lr|test|stop|custom:...>' */
	YLP_CMD_ROT           = 25, /* rot/ori / 'rot <0|1|2|3|off|live|auto>' */
	YLP_CMD_BT            = 26, /* bt / 'bt <0|1|2|3|scan|status>': WCN7860 Bluetooth control */
	YLP_CMD_ADSP          = 27, /* adsp: Hexagon ADSP PAS + GLINK diagnostic status */
	YLP_CMD_IMU           = 28, /* imu/sns / 'imu axis <hex>' / 'sns axis <hex>' */
	YLP_CMD_AUDIO         = 29  /* audio/aud / 'audio [probe|test [l|r|lr|off]|vol <0..100>|mute|unmute|stop]' */
};

struct ylp_usb_cmd_result {
	enum ylp_usb_cmd_kind kind;
	int32_t                arg0;
	int32_t                arg1;
	int32_t                arg2;
	char                   text[40];
};

struct ylp_usb_cmd_parser {
	char    line[48];
	uint8_t len;
	uint8_t overflow;
};

void ylp_usb_cmd_parser_init(struct ylp_usb_cmd_parser *p);
bool ylp_usb_cmd_parser_feed(struct ylp_usb_cmd_parser *p, char ch, struct ylp_usb_cmd_result *out);

/* --- Verified SM8850 PMK8850 SDAM2 Reboot-to-Bootloader Helpers (dtbo_a_03..07 + qcom-reboot-reason.ko) ---
 * PMK8850@0 (SID=0), sdam@7100 (PID=0x71), restart@48 (REG=0x48, bits=<1,7>):
 * reason "bootloader" = 0x02 -> shifted into bits[7:1] = (0x02 << 1) = 0x04, preserving bit 0! */
#define YLP_PMK8850_SID               0U
#define YLP_PMK8850_SDAM2_PID         0x71U
#define YLP_PMK8850_RESTART_REG       0x48U
#define YLP_PMK8850_REASON_BOOTLOADER 0x02U

static inline uint8_t ylp_pmk8850_reboot_rmw(uint8_t old_val, uint8_t reason) {
	return (uint8_t)((old_val & 0x01U) | ((uint8_t)(reason & 0x7FU) << 1));
}
static inline bool ylp_pmk8850_reboot_verify(uint8_t expected, uint8_t readback, uint8_t want_reason) {
	return (readback == expected) && (((readback >> 1) & 0x7FU) == (want_reason & 0x7FU));
}

#ifdef __cplusplus
}
#endif
#endif /* YLP_USB_CDC_PROTO_H */
