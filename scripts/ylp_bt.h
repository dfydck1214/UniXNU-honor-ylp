/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * Lenovo Legion Y700 Ylp (TB324ZC / SM8850 qcom,canoe v2) WCN7860 Peach/Brahma
 * Bluetooth kernel driver public interface.
 *
 * Strictly opt-in via boot-arg `ylp-bt=0|1|2|3` (or `bluetooth=1` -> mode 3)
 * and USB/usbmux console command `bt [0|1|2|3|scan|status]`.
 * Default (ylp-bt=0) touches ZERO Bluetooth hardware, clocks, rails, or SMMU slots.
 */
#ifndef YLP_BT_H
#define YLP_BT_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Boot-time entry point (called alongside ylp_wifi_init).
 * Reads `ylp-bt` (0..3) and `bluetooth` (1 -> 3).
 * In mode >= 3, synchronously publishes /chosen/mac-address-bluetooth0,
 * /arm-io/bluetooth/local-mac-address, and IOService("bluetooth") before userland starts. */
void ylp_bt_init(void);

/* Stage 1 probe: shared WCN power + L6K_E1, QUP3 SE5 clocks (GCC+0x52018 CAS + DFS/RCG2),
 * Apps-SMMU SID 0x04C3 bypass + UFS census, 16-byte GENI DMA loopback, BT_EN pulse,
 * TLMM GPIO 24..27 func 1, and raw ROM EDL version (0xFC00 [0x19]) + board-ID ([0x23]). */
int ylp_bt_stage1_probe(void);

/* Stage 2 / 3 bring-up: full QcaBluetooth qbt_boot(3.2 Mbaud) loading
 * bluetooth_a:/image/brhbtfw20.tlv + brhbtnv20.b<id>/brhbtnv20.bin via read-only
 * UFS LUN 4 FAT12, dedicated GENI SPI 587 (INTID 619; TLMM summary INTID 240
 * intentionally NOT unmasked), and UART.SK transport. */
int ylp_bt_bringup(unsigned mode);

/* Symmetric quiesce: qbt_shutdown, quiesce GENI, mask IRQs, drive BT_EN LOW,
 * unmux GPIOs 24..27, sibling-safe GCC+0x52018 release, restore Apps-SMMU slot +
 * UFS census check, and ylp_wcn_power_put(YLP_WCN_BT). */
int ylp_bt_quiesce(const char *reason);

/* Kernel-only 5s HCI discovery scan (Classic Inquiry + LE Extended Scan).
 * Requires Stage 2+ ready and no active bluetoothd UART.SK session. */
int ylp_bt_scan(void);

/* Format live status / diagnostic snapshot for USB/usbmux `bt` console command. */
size_t ylp_bt_format_status(char *buf, size_t len);

/* Format last kernel `bt scan` results for USB/usbmux console. */
size_t ylp_bt_format_scan(char *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* YLP_BT_H */
