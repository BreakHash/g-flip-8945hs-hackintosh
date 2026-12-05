# 故障处理和回退

本页主要对应 **2026-12-01 历史快照**。2026-12-05 的 EFI、RyzenHV / Docker 和单次显卡修正已另行留档，状态与限制见 [最新更新](UPDATE-20261205.md)。不要把历史验证当作最新候选的验证。

先保留日志和当前文件，不把所有保护措施一起删除。下列开关只影响之后的启动；不会立即重启电脑或结束当前桌面。

## 显卡安装后黑屏或反复进入登录界面

如果还能进入终端：

```sh
sudo bash scripts/desktop-gpu.sh --disable
```

保存工作后手动重启，回到固件基础显示。这个命令会创建 `phxboot-off`、删除桌面启动标记并清除 `phxfb-boot`，不会删除驱动和备份。

如果系统已无法使用，从事先准备并测试过的救援 U 盘启动。必要时在救援 EFI 里禁用 `PhxBringup.kext`；不要改硬盘分区。进入 Recovery 后，先在磁盘工具中挂载 / 解锁正确的 Data 卷，再定位这个系统的 `Users/Shared/gpu`，创建 `phxboot-off` 并移走 `phxboot-m2`。不要对未确认的卷名直接照抄路径。

生成的 `rescue` 配置也会禁用 PhxBringup 并清理桌面 NVRAM 标记，但本次没有实际用该 U 盘完成启动验证。已有可启动救援盘的优先级更高。

## 启动时额外重启了一次

先看 `/var/log/phxboot.log`，再检查配套版本。以前发生过的原因是旧工具拒绝 build 48，并由 M2 保护主动重启，不是日志已经证明出现了内核 panic。

应核对：

- 内核 build 48，ABI 1.12，4K 布局标记匹配。
- `phxctl` SHA-256：`c7e37670199191342be42ae5045c2d0fc510b56339467bec978f3564f4064ac9`。
- `mesboot` SHA-256：`7699cca8dab136552a8c0676cf10ff26eb7cf74e88043ca931b40229674e29ee`。
- 布局检查脚本存在，且没有报告 scanout 与 PSP / TMR 等保留区重叠。

看到 `phxboot-off` 或 `phxboot.pending` 先查原因。不要循环删标记、反复强制接管桌面。

## 有画面但没有桌面加速

```sh
bash scripts/desktop-gpu.sh --status
ioreg -r -c NMXAccel -d0
sysctl debug.nvaccelfb debug.nvaccel_iop debug.nvaccel_iop_ok debug.phx_hang_kills
tail -80 /var/log/phxboot.log
```

基础画面可能完全正常，但 WindowServer 仍在固件 framebuffer。应按 INSTALL.md 先验证运行环境，再 arm，并手动重启。`Metal 3` 字样和插件文件存在都不能单独证明桌面已经由 GPU 合成。

## 4K 显示异常、残影或布局检查拒绝

先恢复已验证的 USB-C 直连和单显示器，不接转接坞。不要去掉布局检查，不手写 GPU 寄存器，不把 `PSPOffset` 调回 17MiB。HDMI GOP 1440p 不会因为把界面缩放设成 1080p 就变成物理 4K。

快速拖动的短暂残影尚未修复。视频解码驱动不会自动解决桌面帧复制问题。

## Wi-Fi 和音箱

Wi-Fi 先核对只启用 ForbiddenItlwm、使用匹配的 macOS build，并按 [FIXES.md](FIXES.md) 重建网络位置。AirDrop、接力未在本机验证，不要为打开这些功能同时升级多套蓝牙组件。

EDIFIER R19BT 蓝牙播放已确认正常；USB 播放破音仍待修复。重启 CoreAudio 会打断所有应用声音，不应将它加入每次开机的默认修复脚本。

## 回退运行环境

新安装脚本在 `/Library/Application Support/GFlipHackintoshBackups/<时间戳>/` 备份原路径下的 GPU 目录、PhxAccel、PhxGPU、GPUBundles、LaunchDaemon 和旧 AuxKC（原先存在的项）。该目录还可能包含 NVRAM 身份，只供私人恢复，不上传。

回退前先关闭 GPU，再从基础显示环境确认备份属于同一系统 / 同一 build，逐项恢复原路径、所有者和权限。若目标系统已重装或升级，**不要恢复旧 AuxKC**；恢复合适的 kext 后在目标系统重新生成。不要在工作中的 WindowServer 里反复替换驱动并立即重启服务。

内核 / EFI 故障则从完整私人 EFI 备份恢复，不从公开脱敏模板中猜自己的序列号。当前仓库没有执行自动批量回滚，也没有测试跨 macOS build 恢复。

## 提交 issue 时带什么

提供主板 / BIOS、CPU、GPU PCI ID、网卡型号、系统 build、显示器和线缆连接方式、从哪一个 release 开始出错，以及是否修改过 EFI。优先给出可复现步骤和必要的日志片段。

去掉序列号、MLB、ROM、SystemUUID、Apple ID、SSID / 密码、MAC、磁盘 UUID、个人路径。不要直接上传整份 EFI、NVRAM 转储、完整 crash report 或私人离线包。
