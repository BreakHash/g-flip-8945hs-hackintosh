# TianBei G-FLIP · Ryzen 9 PRO 8945HS 黑苹果

记录这台 **G-FLIP / Ryzen 9 PRO 8945HS / Radeon 780M（1002:1900）/ Intel AX200** 的 EFI、驱动组合、修复过程和重装顺序。系统仍是 **macOS 26.7.3（25G342）**。最后整理：2026-12-05，Asia/Shanghai。

**12 月 5 日有新修改，也有尚未解决的问题。** 最新显卡资源修正已通过一次实际重启和约 6 分钟的启动观察，桌面为 4K 60Hz；目前仍保留关闭保护，单次启动令牌已消费，下次没有自动接管桌面的授权。长期稳定性、最新版本的视频硬解和 4K 花屏修复尚未验证。不会把这个状态标成“全部修复”或“一键稳定版”。

## 这次新增了什么

| 内容 | 已有证据 | 当前结论 |
| --- | --- | --- |
| RyzenHV 0.7.8 | 16 个逻辑 CPU 可用，VM / vCPU 生命周期及 Docker 容器运行通过 | 本机验证通过；其它虚拟机软件未实测 |
| Docker Desktop 4.97.0 / HyperKit | 官方应用未修改，hello-world、重启和退出重开通过 | 固定此版本；不直接套用到其它后端 |
| Docker 残留 hyperkit.pid | 维护程序核对进程身份；3 次实际重启 / 重开及容器验证通过 | 新增源码、配置生成工具和复测记录 |
| 第二层 OpenCore 菜单 | `ShowPicker=false`，用户确认重启后直接进入 macOS | 第一层 rEFInd 保留；私人恢复工具不公开分发 |
| H.264 / HEVC / AV1 | 12 月 2 日浏览器每种 16 帧、128×96、8-bit、哈希一致且有 VCN 提交 | 该版本的小样本通过；不是最新候选或 4K 长播放的证明 |
| 显卡资源分配修正 | GPUVM 回收、资源所有权、提交序列等离线检查通过；12 月 5 日一次启动通过 | 已留存源码和匹配二进制，仍为单次试启参考 |
| USB-C → DP | 本次启动记录到 3840×2160 60Hz、桌面加速 | 不扩大到所有 DP 端口、多屏或长期稳定性 |
| 4K 视频花屏 / WindowServer | 仍有历史崩溃和 VP9 画面混帧记录 | 尚未证明全部解决；不默认启用最新修正 |

## 先看对应的文档

- [2026-12-05 更新、验证范围与已知问题](docs/UPDATE-20261205.md)
- [当前原机备份与重装清单](docs/REINSTALL.md)
- [RyzenHV / Docker 及 PID 维护](docs/DOCKER-RYZENHV.md)
- [双层引导菜单说明](docs/BOOT-MENU.md)
- [硬件与适配范围](docs/HARDWARE.md)
- [历史安装流程](docs/INSTALL.md)、[修复记录](docs/FIXES.md)、[故障回退](docs/TROUBLESHOOTING.md)
- [组件与来源](docs/COMPONENTS.md)、[源码与构建说明](docs/BUILD.md)

## 文件怎么对应

| 路径 | 用途 |
| --- | --- |
| `EFI/`、`runtime-overlay/` | 2026-12-01 历史基线，保留原文件哈希，不代表长期稳定性已通过 |
| `snapshots/2026-12-05/EFI/` | 最新 EFI 脱敏参考：含 RyzenHV、菜单调整和最新试验内核 |
| `snapshots/2026-12-05/runtime-reference/` | 本次安装的 Metal / Mesa 二进制参考；不是完整运行环境安装包 |
| `snapshots/2026-12-05/boot-reference/` | 单次启动保护的代码参考；没有私人部署清单和启动令牌 |
| `sources/resource-repair-20261205/`、`patches/20261205-*` | 本次已安装候选的源码输入、修正补丁和离线摘要 |
| `optional/docker-restart/` | 原 PID 维护程序源码和仅生成文件的准备脚本 |
| `evidence/`、`manifests/` | 分日期的验证事实、SHA-256 和来源 |

**公开 EFI 仍需补齐 `apfs_aligned.efi`、`HfsPlus.efi`、`PhxXhciKick.kext` 三项组件，并填入自己的 SMBIOS。** 原机完整文件及身份只在仓库外的私人备份中。公开快照不能独立完成全新安装。

辅助脚本已增加限制：历史显卡安装 / arm 操作必须匹配原始内核 UUID，不能因为都叫 build 48 就混装；最新快照只允许自动生成禁用 PhxBringup、显示启动菜单的救援配置。新生成的救援 EFI 还没有做物理 U 盘启动验证。

## 仍需注意

睡眠唤醒未修复；USB 音箱播放仍有破音，EDIFIER R19BT 蓝牙播放是已确认可用路径。CPU 8 核 16 线程可用，但持续睿频 / 温控未完整验证。全 USB 映射、有线网络、板载声卡、指纹、机身副屏和多屏没有完整验证。

改动按日期保存，禁止把不同快照中的内核、Metal 插件、Mesa、解码组件和启动策略随意拼接。没有在本次整理中进行抹盘重装、GPU 压测、浏览器播放测试、Docker 重启或驱动部署。

下载见 [Releases](https://github.com/BreakHash/g-flip-8945hs-hackintosh/releases)。上一次完整历史快照仍在 [v0.1.0-20261201](https://github.com/BreakHash/g-flip-8945hs-hackintosh/tree/v0.1.0-20261201)。新版本是带明确限制的归档更新，不保证所有同 CPU 电脑直接套用。

驱动工作来自 [nullarc](https://github.com/luuumi-dev/nullarc)、[NullMoth](https://github.com/nullmoth/nvidia-macos-driver)、[OpenCore](https://github.com/acidanthera/OpenCorePkg)、[AMD-OSX](https://github.com/AMD-OSX/AMD_Vanilla)、[ForbiddenItlwm](https://github.com/retropineaple/ForbiddenItlwm) 和 [RyzenHV](https://github.com/OverlordDev/ryzen-hypervisor.framework)。新增文档和辅助脚本使用 [MIT](LICENSE)，第三方组件保留原许可，见 [第三方说明](THIRD_PARTY_NOTICES.md)。
