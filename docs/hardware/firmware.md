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
| `boot_a` / `boot_b` | `/dev/block/sde27` / `sde68` | 100,663,296 | `b4cd5d423caef2f2ef811c09711be9a0549c36e3d93b815721a62445e78f4746` | yes |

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

## UEFI FD load geometry (xbl_config `qcom,uefimem`)

`xbl_config_a` carries the text register map that names the boot carve-outs.
The entries that matter for the UEFI build:

| label | address | note |
|---|---|---|
| `kUEFI_FD` | `0xC6800000` | 4 MiB reserved region (`0xC6800000`–`0xC6C00000`) |
| `kUEFI_Stack` | `0xC6E0D000` | stack top at `kSEC_Heap` `0xC6E4D000` |
| `kFV_Region` | `0xC72D9000` | |
| `kKernel` | `0xC7800000` | |
| `kDisplay_Reserved` | `0xFC800000` | splash region, matches `/reserved-memory` |

Same convention as the SM8850 wuji and baldur packages: FD image base
`0xC6900000` inside the 4 MiB region, `FD_SIZE = 0x300000` (3 MiB). The build
reads it from the Mu-Silicium config `Resources/Configs/ylp.toml`
(`[uefi_fd] base`, `size`); `firmware/mu-silicium/ylp.toml` records the same
values for this device tree.

DTBO (`ro.boot.dtbo_idx=1`): 3 entries; board DTB is entry 2 (`0xe622`, 469033
bytes, `model = "Honor Technologies, Inc. YLP base on Canoe QRD + ST54L + Pandeiro"`).
vendor_boot: header v4, page 4096, ramdisk 25675534 bytes (LZ4 legacy frame),
dtb 4991652 bytes.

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
- `Include/{APRIORI,DXE}.inc` reference five prebuilt drivers under
  `Binaries/ylp/QcomPkg/Drivers/<name>/<name>.inf`:

  | module | FILE_GUID | depex |
  |---|---|---:|
  | ChipInfo | `10E193DF-9966-44E7-B17C-59DD831E20FC` | 36 B |
  | EnvDxeEnhanced | `90A49AFD-422F-08AE-9611-E788D3804845` | 2 B |
  | HWIODxeDriver | `AF9763A2-033B-4109-8E17-56A98D380C92` | 18 B |
  | PlatformInfoDxeDriver | `B105211B-BBBD-4ADD-A3B0-D1CF4A52154C` | 18 B |
  | SmemDxe | `F541D663-4A48-40AA-AABF-FF158CCAE34C` | 2 B |

- `python3 firmware/mu-silicium/make-binaries-ylp.py --uefi fw_uefi_a.img
  --out <uefi checkout>/Binaries/ylp [--raw-dir RawFiles]` generates that tree
  from the stock image: PE32 bytes, the FFS DXE_DEPEX section as `<name>.depex`,
  and an INF with the stock FFS GUID, `MODULE_TYPE = DXE_DRIVER`,
  `ENTRY_POINT = EfiEntry` and `[Binaries.AARCH64] DXE_DEPEX|PE32`.
- `RawFiles/SecParti.cfg` is the generic Qualcomm partition config (copied from
  Project-Silicium/Device-Binaries, pagani directory); `RawFiles/Panel_ylp_*.xml`
  are only referenced when `USE_CUSTOM_DISPLAY_DRIVER == 1` (it is 0) and are
  not needed for the first build.
- The Mu-Silicium behaviour patches on these stock drivers (ButtonsDxe power
  key, PmicDxe/SPMI, TzDxeLA, UsbConfigDxe, UsbMsdDxe, UFSDxe) are not applied
  yet; the Lenovo-Y700 reference sites are kept in
  `firmware/mu-silicium/wuji-make-binaries-legacy.py`.

## Reproduction

```sh
/data/local/tmp/su -c 'dd if=/dev/block/by-name/dtbo_b of=/data/local/tmp/fw_dtbo_b.img bs=1M'
/data/local/tmp/su -c 'chmod 644 /data/local/tmp/fw_dtbo_b.img'
adb -s HOST:PORT pull /data/local/tmp/fw_dtbo_b.img fw_dtbo_b.img
sha256sum fw_dtbo_b.img
```
