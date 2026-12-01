# TianBei G-FLIP · Ryzen 9 PRO 8945HS 黑苹果记录

把这台机器目前能用的 EFI、驱动组合、修复过程和重装顺序固定下来。下次重装照着恢复，同硬件的朋友也可以据此适配。

**实机：TianBei G-FLIP / Ryzen 9 PRO 8945HS / Radeon 780M / Intel AX200。系统：macOS 26.7.3（25G342）。记录日期：2026-12-01，Asia/Shanghai。**

当前已验证 USB-C 原生 4K 60Hz、1920×1080 HiDPI、Metal 设备及桌面加速、Wi-Fi 和蓝牙音箱播放。显卡驱动仍为实验性方案，睡眠、视频硬解、HDMI 4K 和快速拖动残影等问题尚未解决。这里记录的是正在使用的配置，**还没有做过一次全新抹盘重装验证，也不承诺所有同 CPU 电脑直接套用就成功**。

## 先从这里看

| 你要做什么 | 文档 |
| --- | --- |
| 确认自己的硬件是否匹配 | [硬件与适配范围](docs/HARDWARE.md) |
| 第一次安装 | [完整安装顺序](docs/INSTALL.md) |
| 这台原机以后重装 | [原机重装清单](docs/REINSTALL.md) |
| 了解修复了什么、哪些只是绕过 | [问题与处理记录](docs/FIXES.md) |
| 黑屏、额外重启、Wi-Fi 异常 | [故障处理与回退](docs/TROUBLESHOOTING.md) |
| 查具体驱动、版本、来源和哈希 | [组件说明](docs/COMPONENTS.md) |
| 查看源码、补丁与构建方式 | [源码和构建](docs/BUILD.md) |

## 当前状态

| 项目 | 实机结果 | 范围与限制 |
| --- | --- | --- |
| 启动 | 已验证 | OpenCore `DBG-109-2026-10-21`，SMBIOS `MacBookPro16,1` |
| CPU | 8 核 16 线程可用 | 短时并行调度通过；持续睿频、功耗和温度管理未完整验证 |
| 780M 显示 | USB-C → USB-C：3840×2160 / 60Hz | 当前显示器 Redmi 27 NU；不代表 HDMI / DP / 多屏也通过 |
| HiDPI | 已验证 | 物理 4K，界面逻辑 1920×1080，缩放 2× |
| Metal / 桌面加速 | 已验证基础功能 | `PhxAMDFB` + `NMXAccel`；不等于完整 Metal 兼容 |
| 4K GPU 校验 | 8,294,400 像素，错误 0 | 2026-12-01 22:39，使用系统默认插件；短测试不代表长期稳定 |
| Wi-Fi | Intel AX200，可联网，重启后保留 | `ForbiddenItlwm 0.7.0-alpha.4`；AirDrop 未实测 |
| 蓝牙音箱 | EDIFIER R19BT 播放正常 | 用户确认；其他蓝牙功能未完整验证 |
| USB 音箱 | 仍有播放破音 | 换口、重启音频服务、缓冲试验均不能算已修复 |
| NVMe | 识别、TRIM、SMART 通过 | 系统盘 Lexar NM620 1TB；长期压力测试未做 |
| 睡眠 / 唤醒 | 未修复 | 目前关闭自动睡眠和自动熄屏作为保护措施 |
| H.264 / HEVC / AV1 硬解 | 未验证成功 | build 48 内核已加载，视频引擎和新解码用户态组件未纳入本快照 |
| 快速拖动残影 | 未修复 | 停止拖动后很快消失，原因尚未确认 |
| iStat Menus | 已做显卡访问隔离 | 缓解措施，RADV 根因未修复；原触发动作未完整复测 |
| 有线网络 / 全 USB 映射 / 板载声卡 / 指纹 / 机身副屏 | 未验证 | 不能根据“装了驱动”判断功能可用 |

结果依据见 [已脱敏验证摘要](evidence/verified-2026-12-01.json)。更早的 HDMI 1440p 记录已经被后来的 USB-C 4K 验证取代；不要把两条输出路径混为一谈。

## 仓库里有什么

- `EFI/`：从现用分区只读导出的 OpenCore 配置、ACPI 和驱动，已清空 SMBIOS 身份，排除旧备份、NVRAM 文件和日志。
- `runtime-overlay/`：现用 Metal 插件、build 48 配套工具、4K 内存布局检查和开机脚本。**EFI 本身不包含系统显卡运行环境。**
- `manifests/`：文件 SHA-256、上游固定版本和授权来源。
- `sources/`、`patches/`：已使用组件的源码快照和相对上游提交的改动。
- `scripts/`：生成个人 EFI、组装运行环境、安装前检查、桌面加速开关和发布校验。

**公开包不是直接复制就能启动的成品。** 当前 EFI 使用的 `apfs_aligned.efi`、`HfsPlus.efi` 和 `PhxXhciKick.kext` 需从自己合法取得的 EFI 中补齐。前两项是 Apple 来源的文件，后一项尚未找到可核实的公开源码和授权；这里保留路径及精确校验值，不代为再分发。脚本遇到缺项或版本不一致会停止，不会静默生成不完整的引导。详见 [组件说明](docs/COMPONENTS.md)。原机的完整 EFI 则保存在仓库外的私人离线备份中。

## 最重要的几件事

1. 按 [安装文档](docs/INSTALL.md) 的顺序操作：先备份和救援 U 盘，再准备个人 EFI，进入系统后恢复运行环境，最后启用桌面加速。
2. 保持已验证的 USB-C 直连显示器。改变显示输出会改变 GOP 和显存布局，不能只改分辨率数字。
3. build 48 内核必须配套本仓库的 `phxctl`、`mesboot` 和 `display-layout-guard.py`。混用旧 build 34 工具会导致初始化被拒绝，并可能触发保护性重启。
4. 公开配置没有序列号。给原机重装时恢复自己的身份；给另一台机器安装时生成它自己的 SMBIOS。不要上传生成后的配置。
5. 不要一边重装一边升级系统、OpenCore 或显卡组件。本快照只验证了 `26.7.3 / 25G342`。

## 下载与致谢

下载 [Releases](https://github.com/BreakHash/g-flip-8945hs-hackintosh/releases) 中同一日期的公开快照及 SHA256SUMS，或克隆本仓库。大型且未修改的显卡依赖由脚本从固定的上游 `v0.4.0-alpha` 包获取，也支持本地离线 ZIP。

核心工作来自 [nullarc](https://github.com/luuumi-dev/nullarc)、[NullMoth](https://github.com/nullmoth/nvidia-macos-driver)、[OpenCore](https://github.com/acidanthera/OpenCorePkg)、[AMD-OSX](https://github.com/AMD-OSX/AMD_Vanilla)、[ForbiddenItlwm](https://github.com/retropineaple/ForbiddenItlwm) 及各 kext 作者。本仓库用于记录这台 G-FLIP 的适配，不把上游驱动当作自研成果。

原始文档和新增辅助脚本使用 [MIT](LICENSE)；第三方驱动和改动保留原授权，尤其 Metal 插件及加速器为非商业授权。详见 [第三方说明](THIRD_PARTY_NOTICES.md)。不提供 macOS 镜像、AppleHDA、系统内核集合或 BIOS / VBIOS 镜像。
