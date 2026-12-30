# UniXNU-honor-ylp — 荣耀 MagicPad 3 Pro 13.3（YLP-W00）

Honor MagicPad 3 Pro 13.3（型号 `YLP-W00`，内部代号 `YLP`，设备 `HNYLP-Q`，高通 `SM8850P` / `canoe`）的
[UniXNU](https://github.com/UniXNU/UniXNU) 设备仓库，目标是以 UEFI + `fastboot boot` 纯内存启动方式运行
iPadOS 27.0.1（`24A446`, arm64e）与 macOS 27.3（`26C5035r`, arm64e）。

> **状态：移植刚起步（2026-12-30）。** 本仓库当前是从 [K1ym/UniXNU-wuji](https://github.com/K1ym/UniXNU-wuji)
> （联想 Y700 五代，同为 SM8850 `canoe` 平板）整体改名而来的**可编译基线骨架**，已按本机实测更新
> `board.toml` 的设备身份与 `userdata` 几何；其中的 DTS、XNU 补丁、驱动源码、UEFI 平台包与
> 打包脚本**仍然带着原板（联想 Y700）的硬件假设，尚未移植到 YLP-W00**。目前还没有生成过可启动镜像。

## 本机硬件事实（2026-12-30 实机采集）

来源：`adb`（hnubl CVE-2026-99491 临时 root）、`/sys/firmware/fdt`、`/proc/bootconfig`、`getprop`。
原始记录在仓库外的 `tablet-info/`（fdt.dtb 950,193 字节、bootconfig.txt、getprop.txt、dmesg.txt 等）。

| 项目 | 值 |
| --- | --- |
| 机型 / 型号 | Honor MagicPad 3 Pro 13.3 / `YLP-W00`（`HNYLP-Q`） |
| SoC | Qualcomm SM8850P，`ro.board.platform=canoe`，soc_id 661，`machine=CANOEP` |
| 系统 | Android 17，MagicOS `11.0.0.117(SP4C00E117R102P1)`，build `11DLDLD117SP4C00E117` |
| 启动 | slot **`_b`**，`dtb_idx=6`，`dtbo_idx=1`，`verifiedbootstate=green`，`vbmeta.device_state=locked` |
| 内存 | 12 GiB（bootconfig `ddr_size=12`）；高区 `0x8_8000_0000..0xB_0000_0000`，低区 `0x8000_0000..` |
| 存储 | UFS，`1d84000.ufshc` / `1d80000.ufsphy_mem`；`userdata = /dev/block/sda65` |
| userdata | sysfs start `48463872` / size `947261440`（512B 扇区，逻辑块 4096）→ 4K LBA `6057984..124466639` |
| 分区表 | `super=sda64`、`userdata=sda65`、`efisp=sda66`（GUID 分区） |
| 屏幕 | 3200×2136（hact 3200 / vact 2136），13.25"，165 Hz 档，双 DSI C-PHY，连接器 `card0-DSI-1` |
| 触控 | `honor,thp`（SPI `a88000.spi`，vendor 0x2888，input_mt_wrapper） |
| Wi-Fi | WCN7861 系列，`cnss_pci`（driver `peach_v2`），`17cb:110e`，`/soc/pcie@1c00000/pcie_rp/cnss_pci0` |
| GPU | Adreno 840v2 |
| USB | DWC3 `a600000` |
| 电源 | PMK8850 + PMIH0101 + PMH0110（×4） |
| 音频 | `canoe-asoc-snd-card`（含 WSA884x 功放） |
| 内核（安卓侧） | `6.12.58-android16-6-g142ddad31e60-abogki576095858-4k`，4K 页，支持最大 16K 页 |

## 解锁与备份（已完成）

- 解锁方式：hnubl 3.3.1（`net.hawyn.honor8e5ubl`）假回锁解锁，CVE-2026-99491 提权链；需要每次重启后重新
  经无线调试 + 提权（临时 root，重启失效）。**不要更新系统，否则解锁与兼容性假设会失效。**
- 已验证：解锁后系统可正常启动（出现三次开机动画后进入系统），`ro.boot.flash.locked=1`、
  verified boot 状态为 green（假回锁特征），`/dev/block/by-name/efisp` 已写入。
- 已备份：`/sdcard` 全量 2767 项（PC 上 `tablet-backup/sdcard-20261230.tar.gz`，393 MB）；hnubl 分区备份
  `abl_a/b`、`init_boot_a/b`、`slot_active_b`、GPT（`D:\Users\ld\Documents\deepseek-harness\default-workspace\tablet-backup\ublbackup_20261230_030948`，51 文件 25.7 MB）。
- 官方 macOS 恢复镜像：`UniversalMac_27.3_26C5035r_Restore.ipsw`（27,206,093,542 字节，sha256 `1f372fa17c2a6c7e10fd135213b928028e9fbe73d54b949deb6c04bea57c93fa`），
  已在 `D:\UniXNU\` 下载并校验。这是**原料**，不能直接 fastboot 刷入。

## 仓库目录

| 路径 | 现状 |
| --- | --- |
| `board.toml` | 已更新 [board] 身份与 [userdata]、固件路径（Honor）；其余沿用 wuji 基线待改 |
| `configs/` | `ylp_ipados27_defconfig` / `ylp_defconfig` / `ylp_macos_defconfig`（wuji 基线） |
| `dts/ylp.dts` | **仍是 wuji 的板级 DTS**（内存/屏/触控均为联想 Y700），必须按 YLP 的 fdt.dtb 重写 |
| `soc/sm8850/` | 本地过渡 SM8850 SoC 层（dtsi、XNU 补丁） |
| `patches/` | wuji 的 XNU 设备补丁（29 个 xnu-12377、12 个 xnu、Mesa、AdrenoMetal） |
| `scripts/`、`platform` | wuji 的驱动与打包脚本（已随改名统一为 ylp 前缀） |
| `firmware/` | wuji 的 Mu-Silicium 平台包（`ylpPkg`） |
| `porting.toml` | wuji 的移植记录，待逐项改为 YLP 的证据 |

## 移植路线（按优先级）

1. **让配置可解析**：按 UniXNU `docs/porting` 修正 `board.toml` → 用 `scripts/package.sh --check` 过校验。
2. **板级 DTS**：从 `tablet-info/fdt.dtb` 反解出 YLP 的内存节点、保留内存、GIC、计时器、GPIO/PMIC 地址，
   重写 `dts/ylp.dts`（CPU 拓扑、UART、USB、UFS、显示、触控、Wi-Fi）。
3. **UEFI 平台包**：从 `Mu-Silicium` 建立 `Platforms/Honor/ylpPkg`（内存映射、显示、UFS、USB、按钮），
   或先做“无屏 + USB 串口”最小 UEFI 以打通 fastboot boot。
4. **XNU 驱动**：替换/重写 wuji 的 DPU 面板驱动（3200×2136 双 DSI）、honor,thp 触控、WCN7861、PMIC、音频。
5. **打包与 CI**：在 GitHub 仓库跑 `.github/workflows/package.yml`（macOS runner），产出 iPadOS/macOS 镜像，
   再用 `fastboot boot boot.img` 试启动。
6. 首个里程碑（可接受的极小目标）：UEFI 跑到 DarwinBoot、通过 USB 看到串口日志，即使没有屏幕。

## 致谢

- [UniXNU/UniXNU](https://github.com/UniXNU/UniXNU) 上游与 [K1ym/UniXNU-wuji](https://github.com/K1ym/UniXNU-wuji)（SM8850 canoe 同平台基线）。
- hnubl 作者 hawyn（CVE-2026-99491 提权与假回锁解锁）。

本仓库不包含 Apple 镜像、高通专有固件或个人设备 ID。
