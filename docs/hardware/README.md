# YLP-W00 hardware evidence

Evidence captured from a live **Honor MagicPad 3 Pro 13.3 (YLP-W00 / HNYLP-Q)** on
2026-12-30 through wireless ADB, before the bootloader state was changed.
Device serial numbers are redacted.

| Item | Value |
| --- | --- |
| Model / device | YLP-W00 / HNYLP-Q, brand HONOR, board `YLP` |
| SoC | Qualcomm `SM8850P` (`ro.soc.model`), platform `canoe`, soc manufacturer QTI |
| OS at capture | Android 17 (SDK 37), MagicOS `11.0.0.117(SP4C00E117R102P1)` |
| Build fingerprint | `HONOR/YLP-W00/HNYLP-Q:17/HONORYLP-W00/11DLDLD117SP4C00E117:user/release-keys` |
| RAM | 12 GiB (`ro.boot.ddr_size=12`) |
| Active slot | `_b` (`ro.boot.slot_suffix`) |
| DTB / DTBO index | `dtb_idx=6`, `dtbo_idx=1` (`ro.boot.*`) |
| Boot state at capture | `verifiedbootstate=green`, `ro.boot.flash.locked=1` |
| Boot device | `1d84000.ufshc` |
| Display density | 420 dpi (`ro.sf.lcd_density`), 3200x2136 panel |

## Files

| File | Source | Notes |
| --- | --- | --- |
| `bootconfig.txt` | `/proc/bootconfig` | Sanitized (serial replaced with `<redacted-serial>`). |
| `hardware-props.txt` | `getprop` | Curated identity / boot / SoC properties only. |
| `partitions.txt` | `sgdisk -p` output for GPT disks | Partition table dump, timestamps and names as printed by the tool. |
| `by-name.txt` | `/dev/block/by-name` listing | Partition name to block device mapping. |
| `ylp-fdt.dtb` | `/sys/firmware/fdt` | Raw flattened device tree (950,193 bytes), untouched. |
| `firmware.md` | Live partition captures via temporary root | Sizes and SHA-256 of `xbl_config`, `dtbo`, `vendor_boot`, `xbl` and `uefi` (A/B identical); images kept offline. |
| `uefi-build.md` | CI build log (`build-uefi` run 52712836092) | First host-verified YLP UEFI FD: 3 MiB `SILICIUM_UEFI.fd`, FD_BASE 0xC6900000 / FD_SIZE 0x300000. |

## FDT notes (from `ylp-fdt.dtb`)

- Root `model`: `Honor Technologies, Inc. YLP base on Canoe QRD + ST54L + Pandeiro`
- Root `compatible`: `qcom,canoe-qrd`, `qcom,canoe`, `qcom,canoep-cdp`, `qcom,canoep`, `qcom,qrd`
- `qcom,msm-id` includes SoC id `0x295`; `qcom,board-id` is `<0x1f41 0>`
- `/cpus`: 8 CPUs, `enable-method = "psci"`; six `capacity` `0x700` cores and two `0x766` cores
- Display: dual-DSI pipe on the `mdss` controller (see the `dsi0`/`dsi1` and `dsi_phy*` nodes)
- Touch: `honor,thp` node on the SPI bus at `a88000.spi`
- WLAN/BT: `qcom,cnss-peach` node, PCI id `17cb:110e`
- Storage: UFS controller at `1d84000.ufshc`
- PMIC: `pmk8850`, `pmh0101`, `pmh0110`

Parse the DTB with the bundled helper:

```sh
python tools/ylp_fdt.py docs/hardware/ylp-fdt.dtb --stats
python tools/ylp_fdt.py docs/hardware/ylp-fdt.dtb --dump dsi0 2
python tools/ylp_fdt.py docs/hardware/ylp-fdt.dtb --find touch
```
