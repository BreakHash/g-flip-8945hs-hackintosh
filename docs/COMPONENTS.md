# 组件版本与补齐方式

本页主要对应 **2026-12-01 历史快照**。2026-12-05 的 EFI、RyzenHV / Docker 和单次显卡修正已另行留档，状态与限制见 [最新更新](UPDATE-20261205.md)。不要把历史验证当作最新候选的验证。

## 当前 EFI 中的 kext

下表来自现用 config.plist 和各组件 Info.plist。启用不代表功能已经完整验证。各文件 SHA-256 以 [efi-files.json](../manifests/efi-files.json) 为准，恢复时应匹配文件而不是只看版本号。

| 组件 | 文件版本 | 配置状态 | 来源 |
| --- | --- | --- | --- |
| `AppleMCEReporterDisabler.kext` | 1.2 | 启用 | 来源尚未核实 |
| `Lilu.kext` | 1.7.3 | 启用 | [上游](https://github.com/acidanthera/Lilu) |
| `BlueToolFixup.kext` | 2.7.2 | 启用 | [上游](https://github.com/acidanthera/BrcmPatchRAM) |
| `IntelBluetoothFirmware.kext` | 2.5.3 | 启用 | [上游](https://github.com/OpenIntelWireless/IntelBluetoothFirmware) |
| `IntelBTPatcher.kext` | 2.5.3 | 启用 | [上游](https://github.com/OpenIntelWireless/IntelBluetoothFirmware) |
| `AirportItlwm.kext` | 2.4.0 | 禁用 | [上游](https://github.com/OpenIntelWireless/itlwm) |
| `ForbiddenItlwm.kext` | 0.7.0（记录为 alpha.4） | 启用 | [上游](https://github.com/retropineaple/ForbiddenItlwm) |
| `AMFIPass.kext` | 1.4.1 | 启用 | [上游](https://github.com/dortania/OpenCore-Legacy-Patcher/tree/main/payloads/Kexts/Acidanthera) |
| `PhxBringup.kext` | 1.0.0 / build 48 | 启用 | [上游](https://github.com/luuumi-dev/nullarc) |
| `PhxXhciKick.kext` | 1.0.0 | 启用 | 来源尚未核实 |
| `NVMeFix.kext` | 1.1.4 | 启用 | [上游](https://github.com/acidanthera/NVMeFix) |
| `VirtualSMC.kext` | 1.3.9 | 启用 | [上游](https://github.com/acidanthera/VirtualSMC) |
| `USBToolBox.kext` | 1.2.0 | 启用 | [上游](https://github.com/USBToolBox/kext) |
| `UTBDefault.kext` | 1.0 | 启用 | [上游](https://github.com/USBToolBox/kext) |
| `AppleIGC.kext` | 1.9.2 | 禁用 | 来源尚未核实 |

`AirportItlwm` 和 `AppleIGC` 保留原文件与禁用状态，不代表这两项适配已验证。`UTBDefault` 是安装阶段的通用注入，不是一张经过验证的专用 USB 端口映射。

## 公开包需要补齐的三个组件

| 组件 | 保留方式 | 注意 |
| --- | --- | --- |
| `OC/Drivers/apfs_aligned.efi` | 从自己合法取得的现用 EFI 恢复 | 当前 `EnableJumpstart=False`，不能直接删掉驱动，否则可能看不到 APFS 系统卷 |
| `OC/Drivers/HfsPlus.efi` | 从自己的 EFI 或核对过的 [OcBinaryData](https://github.com/acidanthera/OcBinaryData/blob/master/Drivers/HfsPlus.efi) 取得 | 必须与清单哈希相同；不以随便找到的同名文件替代 |
| `OC/Kexts/PhxXhciKick.kext` | 从原机私人备份恢复完整目录 | 当前来源 / 授权未核实，公开包不包含其二进制、Info.plist 和签名；不能声称移除后安装器 USB 已经验证 |

这是 3 个组件、5 个清单文件。公共目录与个人补充文件必须一起才能生成完整 EFI。`prepare-efi.py` 会逐文件比对，任一缺失或哈希不同就停止，输出目录不会创建。

**没有这些文件的新安装者，当前公开快照不能单独完成可启动 EFI。** 可以用文档和源码开展适配，但不要把该状态当作已经适用于全新机器的一键包。以后找到可核实的公开替代来源，并完成实机启动后，再更新公开安装方案。

## UEFI、ACPI 和 AMD 补丁

- OpenCore：`DBG-109-2026-10-21`，文件来自现用 EFI，不能用版本字符串证明它与官方某个 ZIP 字节一致。
- 启用 `OpenRuntime.efi`、`OpenCanopy.efi`、`ResetNvramEntry.efi`、上述 APFS / HFS 驱动；`OpenVariableRuntimeDxe.efi` 禁用。
- 启用 `SSDT-EC`、`SSDT-PLUG-ALT`、`SSDT-USBX`、`SSDT-ALIBFix`；`SSDT-USB-Reset` 禁用。
- ALIB 补丁用于处理本机固件在 macOS 下没有返回值的调用。它不是其他主板通用 ACPI 修复。
- 27 条 AMD 内核补丁保留现用配置，其中核心数替换为 8。原理和后续适配参考 [AMD Vanilla](https://github.com/AMD-OSX/AMD_Vanilla)，本次没有重新生成 CPU 补丁。

## 系统显卡组件

| 组件 | 本快照版本 / 身份 | 安装位置 |
| --- | --- | --- |
| PhxBringup | build 48，ABI 1.12，UUID `2C66EF1B-CD6C-31DC-9307-478FC067A122` | EFI/OC/Kexts |
| PhxAccel | 保持 nullarc v0.4.0-alpha 版本 | /Library/Extensions，目标系统本地生成 AuxKC |
| NVMTLDriver | 当前稳定性修正可执行文件 `64e4e056…` | PhxGPU/NVMTLDriver.bundle |
| Mesa RADV / Vulkan / 翻译器 / LLVM / zstd | 固定 upstream v0.4.0-alpha ZIP 中未修改的文件 | PhxGPU/nvmtl 及插件内部 |
| phxctl / mesboot | 与 build 34 / 48 配对的版本 | /Users/Shared/gpu/phxctl |
| display-layout-guard.py | 4K 保留区与单显示平面检查，接受明确匹配的 build 34 / 48 | /Users/Shared/gpu |
| local.phxboot | 带失败保护和持久 iStat 排除规则的当前脚本 | /Library/LaunchDaemons、/Users/Shared/gpu |

插件放在 `/System/Library/CoreServices/CoreTypes.bundle/Contents/Library/PhxGPU`，由 `/Library/GPUBundles` 链接访问；采用上游在 Data 卷上的路径方案，不分发系统卷镜像。

完整 overlay 校验值见 [runtime-lock.json](../manifests/runtime-lock.json)。内核 VCN 代码存在不代表视频引擎已经启用；新的解码插件、FFmpeg、VCN 开机服务没有打入当前运行环境。

## 版本和授权来源的边界

能定位到上游的组件提供原项目链接与取得的授权文件；[upstream-licenses.json](../manifests/upstream-licenses.json) 记录对应来源。不能根据某个相近版本的授权文件证明所有现用二进制都能逐字节从该上游重建。

AppleMCEReporterDisabler、AppleIGC 和部分 OEM ACPI 的原始提供者尚未核实；保留原文件与标识，不赋予 MIT 再授权。AMFIPass 的本次来源指向 OCLP 的原始发布文件，未找到独立可核实源码；USBToolBox/kext 没有返回单独 LICENSE。复制或再次分发这些第三方文件前应回到原项目核对对应条款。这里的新增文档授权不覆盖它们。
