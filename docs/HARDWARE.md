# 硬件与适配范围

最新软硬件状态见 [2026-12-05 更新](UPDATE-20261205.md)。硬件型号仍为下面这一台，不扩大为其它电脑已经适配。

## 唯一完成本地验证的电脑

| 部件 | 当前实机 |
| --- | --- |
| 厂商 / 机型 / 主板 | TianBei / G-FLIP / G-FLIP |
| CPU | AMD Ryzen 9 PRO 8945HS，8 核 16 线程 |
| 核显 | AMD Radeon 780M，PCI `1002:1900`，RDNA 3 |
| BIOS | AMI，版本 `1.01`，固件日期 `2025-09-02` |
| 内存 | Samsung DDR5-5600，当前系统识别 16GB；通道模式未验证 |
| macOS 系统盘 | Lexar SSD NM620 1TB，TRIM / SMART 正常 |
| 另一块硬盘 | ZHITAI TiPlus7100 2TB；带有其他操作系统及数据分区 |
| 无线 | Intel AX200，PCI `8086:2723` |
| 显示器 | Redmi 27 NU / RMMNT27NU，Windows EDID 缓存与实机记录交叉确认 |
| 显示连接 | 12 月 1 日 USB-C → USB-C；12 月 5 日 USB-C → DP，均记录到 3840×2160 60Hz；最新候选仍未长期验证 |
| 音箱 | EDIFIER R19BT；当前蓝牙播放正常，USB 播放仍有破音 |
| 系统 | macOS 26.7.3，build `25G342`，Darwin 25 |
| SMBIOS | `MacBookPro16,1`，属于引导模拟，不是物理电脑型号 |

“关于本机”中出现 Intel Xeon 或 MacBook Pro 是 SMBIOS / CPU 标识模拟造成的，不能用它们反推真实硬件。没有验证过其它品牌的 8945HS 主机、7840HS / 8845HS / 760M、其它无线网卡或笔记本触控板。

上游 nullarc 的参考机器是 Firebat U6C；它不属于本仓库的本地实测名单。相同 GPU 不代表 ACPI、USB、显示输出、内存布局和 BIOS 都一样。

## BIOS 已知信息

留存照片确认以下菜单存在：

- `Advanced → AMD CBS → NBIO Common Options → GFX Configuration`。
- `iGPU Configuration`、`UMA Version`、`GPU Host Translation Cache`、`TCON INSTANT ON LOGO`、`UMA Carveout Index Max Control` 在当时照片中均为 `Auto`。
- `NBIO Common Options` 中的 IOMMU、PCIe ARI 和 PSPP 项在当时照片中为 `Auto`。

照片只证明当时页面的值，不是一份重装前再次读取的完整 BIOS 导出。本仓库不要求为凑 4K 随意改 UMA、IOMMU 或隐藏寄存器。系统报告的“512MB VRAM”也不能直接当作所有可用 GPU 内存。

制作启动盘时核对 UEFI 启动及固件 Secure Boot 策略，并与 OpenCore 官方说明对应；本配置的 `Misc → Security → SecureBootModel` 为 `Disabled`。固件 Secure Boot 与 OpenCore 的 SecureBootModel 是两个不同设置。其余 BIOS 设置尚无完整照片证明，不能把一般教程中的建议写成这台机器已经验证的值。

## 显示连接决定复现条件

旧 HDMI 路径的 UEFI GOP 只给出了 2560×1440，屏幕会模糊。`Resolution=Max` 只能选择固件已经提供的模式，不能凭空增加原生 4K。

当前 USB-C 直连路径的实际 scanout 是 3840×2160、pitch 3840、offset 0、占用 33,177,600 字节。配套实现将 GOP 保留区扩到 32MiB，PSP 引导区放在 34MiB，并在写入 GPU 前检查重叠。

换线、转接坞、换显示器、切换 HDMI / DP 或多接一台显示器后，必须重新验证。布局检查拒绝启动时应保留保护措施并回退基础显示，不能删掉检查强行运行。
