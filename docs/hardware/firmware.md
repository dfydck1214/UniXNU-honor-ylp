# YLP-W00 firmware partition evidence

Raw partition captures taken from the live **Honor MagicPad 3 Pro 13.3 (YLP-W00)**
on 2026-12-30 (Asia/Shanghai) while slot `_b` was active, using the hnubl 3.3.1
temporary root (CVE-2026-99491 chain, `/data/local/tmp/su`). Each partition was
read with `dd` straight from `/dev/block/by-name/<name>`, pulled over wireless
ADB and hashed on the PC. Nothing was written to the device.

The images are vendor firmware and are kept out of this repository; only the
hashes and geometry are recorded here. Both A/B slots currently hold identical
content for every captured partition.

## Captured partitions

| Partition | Block device | Size (bytes) | SHA-256 | A == B |
| --- | --- | ---: | --- | --- |
| `xbl_config_a` / `xbl_config_b` | `/dev/block/sdb2` / `sdc2` | 1,048,576 | `9940fdae5471014fa49ae17e218e037a205f72155c6880645c666c7f793e9383` | yes |
| `dtbo_a` / `dtbo_b` | `/dev/block/sde31` / `sde72` | 8,388,608 | `b31649c9bc11f139da55178a18abb9006633feb3e17f6bcb6f0a9ac9df57f305` | yes |
| `vendor_boot_a` / `vendor_boot_b` | `/dev/block/sde39` / `sde80` | 100,663,296 | `e66cfa7cc18b60228edb31350d42624742347ab3adf360f0ebfcdd8f08909218` | yes |
| `xbl_a` / `xbl_b` | `/dev/block/sdb1` / `sdc1` | 6,291,456 | `3b391729398b676b6032f3c41105145a50ffacbe51f37088a508fdffa93b2ef5` | yes |
| `uefi_a` / `uefi_b` | `/dev/block/sde16` / `sde57` | 5,242,880 | `c3920bddfe79fae1b73c9a412c1f575f4bcd180fecc38307697470308535ae7c` | yes |

Other relevant block sizes observed at the same time: `abl_a`/`abl_b` 4,194,304 bytes.

## UEFI memory layout (from `xbl_config`)

The XBL config image carries the stock UEFI memory-map strings (in the
`qcom,uefimem` register map). Addresses are taken verbatim from the captured
`xbl_config_b.img`:

| Region label | Base | Notes |
| --- | --- | --- |
| `kUEFI_FD` | `0xC6800000` | start of the 4 MiB FD region |
| `kUEFI_FD_Reserved` | `0xC6C00000` | end of the FD region; `0xC6C00000 - 0xC6800000 = 0x400000` |
| `kCPU_Vectors` | `0xC6E00000` | |
| `kInfo_Blk` | `0xC6E01000` | |
| `kMMU_PageTables` | `0xC6E02000` | |
| `kLog_Buffer` | `0xC6E05000` | |
| `kUEFI_Stack` | `0xC6E0D000` | same as wuji/baldur |
| `kSEC_Heap` | `0xC6E4D000` | |
| `kSched_Heap` | `0xC6ED9000` | |
| `kFV_Region` | `0xC72D9000` | |
| `kUEFI_RESV` | `0xC76D9000` | |
| `kKernel` | `0xC7800000` | |
| `kDisplay_Reserved` | `0xFC800000` | matches `splash_region` in the YLP FDT |
| `kDXE_Heap` | `0xB00F0000` | |
| `kXBL_DT` | `0x81A00000` | |
| `kUEFI_Log` | `0x81CE4000` | |

The UEFI FD placed inside that 4 MiB window uses the same convention as the
wuji and baldur trees: `FD_BASE = 0xC6900000`, `FD_SIZE = 0x300000` (base +
0x100000, 3 MiB), leaving 1 MiB below the image and the reserved tail above.

## Embedded data in `vendor_boot` and `dtbo`

- `vendor_boot` is header v4, page size 4096: `kernel_addr=0x8000`,
  `ramdisk_addr=0x1000000`, `ramdisk_size=25675534`, `dtb_size=4991652`,
  `dtb_addr=0x1f00000`, cmdline `video=vfb:640x400,bpp=32,memsize=3072000 ...`.
  The vendor ramdisk starts with an LZ4 legacy frame (`02 21 4C 18`), and the
  vendor DTB's model is `Qualcomm Technologies, Inc. Canoe Alt. Thermal Profile
  v2 SoC` (extracted to `tablet-info/firmware/extracted/`).
- `dtbo` is a big-endian DTBO table: 3 entries at offsets 0x80, 0x7351 and
  0xe622; entries 0 and 1 are 29,393-byte overlays, entry 2 is the 469,033-byte
  YLP board DTB (`Honor Technologies, Inc. YLP base on Canoe QRD + ST54L +
  Pandeiro`). A/B images are identical.

## Purpose

- `xbl_config` carries the XBL configuration (AOP/CPU/etc. config) used to size
  the SM8850P boot chain that the YLP UEFI platform package must match.
- `dtbo` is what Android actually selects on this tablet (`ro.boot.dtbo_idx=1`);
  the A/B images being identical means slot choice does not change the board's DTB.
- `vendor_boot` (96 MiB) describes the vendor boot image layout expected by the
  YLP firmware; its header and ramdisk are reference material for the UEFI build.

Next step: parse the captured `xbl_config`/`dtbo`/`vendor_boot` locally to derive
the FD load geometry (`fd_base`/`fd_size`, boot partition budget, DRAM layout),
then stand up the YLP UEFI platform package and wire it into
`.github/workflows/package.yml`.

## Stock UEFI partition (`uefi_a` / `uefi_b`)

`uefi_a` is an ELF64 container holding one firmware volume (first `_FVH` at
`0x1028`, FV start `0x1000`, length `0x2aa000`). The FV contains 209 FFS files
and **113 PE32 DXE modules** — the stock Honor/Qualcomm vendor drivers
(`EnvDxeEnhanced`, `SmemDxe`, `ChipInfo`, `PlatformInfoDxeDriver`,
`HWIODxeDriver`, `SPMI`, `PmicDxe`, `TzDxeLA`, `UsbConfigDxe`, `UsbMsdDxe`,
`UFSDxe`, `HonorBoardIdInfoDxeDriver`, `QcomBds`, `DxeCore`, ...).

This is the YLP counterpart of the `Binaries/wuji` blob set consumed by
`ylpPkg/Include/*.inc` (`Binaries/ylp/QcomPkg/Drivers/<Module>/<Module>.inf`).
The modules are extracted locally (not committed, vendor blobs) with
`tools/extract_uefi_modules.py <fw_uefi_a.img> <outdir>`; each `<Module>.efi`
keeps the original PE32 bytes and the manifest records size + SHA-256.
The A/B images are identical.

Notes for the platform package:

- `ylpPkg/ylp.dsc` now carries Honor identity (`PLATFORM_NAME=ylp`,
  `Build/ylpPkg`, SMBIOS HONOR / MagicPad 3 Pro 13.3 / YLP / YLP-W00 / YLP,
  SimpleFb 3200x2136, `PcdUniXNUDeviceModel=ylp`).
- includes reference `Binaries/ylp/...`; the `.inf` files for those prebuilt
  drivers still need to be generated/brought over for the stock modules.

## Reproduction

```sh
/data/local/tmp/su -c 'dd if=/dev/block/by-name/dtbo_b of=/data/local/tmp/fw_dtbo_b.img bs=1M'
/data/local/tmp/su -c 'chmod 644 /data/local/tmp/fw_dtbo_b.img'
adb -s HOST:PORT pull /data/local/tmp/fw_dtbo_b.img fw_dtbo_b.img
sha256sum fw_dtbo_b.img
```
