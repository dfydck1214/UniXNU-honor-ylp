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

Other relevant block sizes observed at the same time: `abl_a`/`abl_b` 4,194,304 bytes.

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

## Reproduction

```sh
/data/local/tmp/su -c 'dd if=/dev/block/by-name/dtbo_b of=/data/local/tmp/fw_dtbo_b.img bs=1M'
/data/local/tmp/su -c 'chmod 644 /data/local/tmp/fw_dtbo_b.img'
adb -s HOST:PORT pull /data/local/tmp/fw_dtbo_b.img fw_dtbo_b.img
sha256sum fw_dtbo_b.img
```
