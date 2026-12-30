# YLP UEFI firmware build (first successful host build)

Status: **host-verified** — the YLP Mu-Silicium UEFI FD links cleanly on CI and produces the
expected 3 MiB `SILICIUM_UEFI.fd`. It has **not** been flashed or booted on the tablet yet.

## Inputs

| Input | Value |
| --- | --- |
| Device repo | `dfydck1214/UniXNU-honor-ylp` |
| UEFI package fork | `dfydck1214/uefi-ylp` (fork of `K1ym/uefi-wuji`, branch `wuji`), `Platforms/Honor/ylpPkg` + `Resources/Configs/ylp.toml` |
| UniXNU core | `0ae5817064e64896e2bdb1b73ec5bbce6d7d68ff` |
| Stock DXE blobs | private `dfydck1214/UniXNU-honor-ylp-artifacts`, `Binaries/ylp` (commit `e67b65a78dd8b2db1c0f77e2ea1f52da92690762`) |
| EDK2 tree | `microsoft/mu_basecore` release/202608 (`cfb93724a06ff86ff5ba971413368a7809ee42a5`, 5 submodules) |
| Workflow | `.github/workflows/build-uefi.yml` (ubuntu-latest, 90 min) |

The five stock modules (`ChipInfo`, `EnvDxeEnhanced`, `HWIODxeDriver`, `PlatformInfoDxeDriver`,
`SmemDxe`) are extracted from the tablet's own `uefi_a` image by
`firmware/mu-silicium/make-binaries-ylp.py`; their blobs stay in the private artifacts repo and
are not committed here. `RawFiles/SecParti.cfg` is the generic Qualcomm config from
Project-Silicium Device-Binaries; the panel raw XMLs are unused while
`USE_CUSTOM_DISPLAY_DRIVER == 0`.

## Runs

| Run | Commit | Result |
| --- | --- | --- |
| 52711658287 | `5304655` | failed — EDK2 `error 000E`: PACKAGES_PATH entry `Silicium-ACPI/Platforms/Honor` does not exist |
| 52712120613 | `f649e0b` | failed — GenSec `ERROR 0001`: FFS name contained literal quotes from `BASE_NAME = "EnvDxeEnhanced"` |
| 52712836092 | `f649e0b` | **success** |

The INF quoting bug was in the generated `.inf` template of `make-binaries-ylp.py`; the fixed
INFs carry the EDK2 style `BASE_NAME = EnvDxeEnhanced` (unquoted), and the updated artifacts
were pushed as commit `e67b65a7`.

## Result

Artifact `ylp-uefi-fd` (run 52712836092, artifact id 18225510272), 709,324 bytes zipped:

```
uefi/Build/ylpPkg/DEBUG_CLANGPDB/FV/SILICIUM_UEFI.fd   3,145,728 bytes (0x300000)
```

Build log tail:

```
Region Size = 0x300000
FVMAIN [99%Full] 3620864 (0x374000) total, 3619096 (0x373918) used, 1768 (0x6e8) free
FVMAIN_COMPACT [21%Full] 3145728 (0x300000) total, 690584 (0xa8998) used, 2455144 (0x257668) free
- Done -
```

The FD is sized exactly `FD_SIZE = 0x300000` at `FD_BASE = 0xC6900000`, inside the
`kUEFI_FD` region (0xC6800000 + 0x400000) reported by YLP's `xbl_config`
(see `docs/hardware/firmware.md`). `FVMAIN_COMPACT` fits with 2.4 MiB free, so driver/DXE
additions still have room.

## Remaining work

1. Wire the FD into a fastboot-bootable payload (`unixnu build payload`; `[bootimg]` in
   `board.toml` still carries the wuji splash region and kernel args).
2. Build the kernel (`ylp_ipados27_defconfig`) on the macOS runner.
3. Flash/boot on YLP and confirm the UEFI menu + DarwinBoot handoff on the 3200x2136 panel.
