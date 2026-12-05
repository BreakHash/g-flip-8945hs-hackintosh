# 第三方组件与授权

本仓库记录一台 G-FLIP 的实际适配组合。驱动、协议实现和系统模拟工作来自各上游作者；本项目不声称拥有这些组件的全部版权，也不为第三方二进制重新赋予 MIT 授权。

| 组件 | 来源与条款 |
| --- | --- |
| OpenCore、Lilu、VirtualSMC、NVMeFix、BlueToolFixup | [Acidanthera](https://github.com/acidanthera)，对应上游授权文件保存在 licenses/ |
| IntelBluetoothFirmware / IntelBTPatcher、旧 AirportItlwm | [OpenIntelWireless](https://github.com/OpenIntelWireless)，保留原授权及上游来源 |
| ForbiddenItlwm | [retropineaple/ForbiddenItlwm](https://github.com/retropineaple/ForbiddenItlwm)，保留原授权及版权 |
| RyzenHV 0.7.8 | [OverlordDev/ryzen-hypervisor.framework](https://github.com/OverlordDev/ryzen-hypervisor.framework/tree/4e28aba35752fb792209599e3229eec06fa72d4d)，保留原包许可文本，见 licenses/RyzenHV-* |
| USBToolBox / UTBDefault | [USBToolBox/kext](https://github.com/USBToolBox/kext)，本次 API 未返回独立 LICENSE；不纳入本项目 MIT 范围 |
| AMFIPass | [OCLP 原发布文件](https://github.com/dortania/OpenCore-Legacy-Patcher/tree/main/payloads/Kexts/Acidanthera)，独立源码与授权尚未核实，不纳入 MIT 范围 |
| AppleMCEReporterDisabler、AppleIGC、OEM ACPI | 来源尚未完整核实；保留现用标识和文件哈希，不宣称是原创 |
| nullarc PhxBringup、phxctl、mesboot 和启动工具 | [luuumi-dev/nullarc](https://github.com/luuumi-dev/nullarc)，MIT 或 GPL-2.0-only，按原文件声明 |
| PhxAccel、NVMTLDriver、对插件的改动 | 源于 NullMoth，PolyForm Noncommercial 1.0.0，仅限非商业用途 |
| 运行环境的大型依赖 | 由使用者从固定上游包取得；条款见下文及 licenses/nullarc-THIRD_PARTY_NOTICES.md |

Required Notice: Copyright (c) 2026 NullMoth Systems (https://nullmothsystems.com)

2026-12-05 参考中的 Metal / 内核 / Mesa 修改与源码同样保留原组件授权。新的 Docker PID 维护源码与本仓库自写的准备脚本属于原机辅助维护部分；不包含 Docker.app、虚拟磁盘、账号配置或容器数据。私人启动令牌和实际部署清单没有公开。

## 大型依赖

脚本从经过 SHA-256 校验的 nullarc `v0.4.0-alpha` ZIP 中取得未修改的 LGPL shader translator、Mesa RADV、Vulkan loader、LLVM、zstd 和 AMD 固件，再覆盖当前已验证的插件可执行文件及启动工具。它不会从本机导出 Apple 二进制、macOS 系统文件或 kernel collections 来公开分发。

上游随包许可文本会保留在组装结果中。对应源地址与原作者通知见 [nullarc 第三方说明](licenses/nullarc-THIRD_PARTY_NOTICES.md)；其中指向上游目录的相对链接以 [原仓库](https://github.com/luuumi-dev/nullarc) 为上下文。运行库按各自原授权使用，不随本仓库文档改成 MIT。

## 没有放入公开包的内容

`apfs_aligned.efi`、`HfsPlus.efi` 和来源尚未核实的 `PhxXhciKick.kext` 只保留文件路径与哈希，由使用者合法取得后在本地补齐。macOS 安装器、AppleHDA、Boot / System / Auxiliary kernel collections、BIOS / VBIOS 镜像、机器身份和网络凭据不在公开包内。

取得的授权文件及 API 来源记录见 [upstream-licenses.json](manifests/upstream-licenses.json)。这些记录用于保留出处，不等于已证明每个现用文件的原始构建过程。首次重装和后续维护时应同时保留自己取得的上游原包及许可文本。
