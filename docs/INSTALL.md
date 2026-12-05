# 第一次安装与恢复驱动

本页主要对应 **2026-12-01 历史快照**。2026-12-05 的 EFI、RyzenHV / Docker 和单次显卡修正已另行留档，状态与限制见 [最新更新](UPDATE-20261205.md)。不要把历史验证当作最新候选的验证。

这份顺序以已运行的 G-FLIP 为依据整理。现用文件及重启结果已校验，但没有在本次整理中抹盘进行全新安装。安装流程中尚未覆盖的环节会明确标出。

## 1. 先备份并准备救援

准备当前完整 EFI、重要数据、可启动的 macOS 安装 U 盘及可回退的基础显示 EFI。将备份放到另一块物理盘；不要只留在将要重装的系统盘上。

本机同时存在 Windows / Linux 和数据分区。先用 `diskutil list` 确认目标盘的型号、容量和分区，再在磁盘工具里选择安装目标。**盘号会变化，不要照抄别人的 disk0 / disk1，更不要格式化整块多系统硬盘。**本仓库脚本不格式化硬盘，也不自动覆盖 EFI 分区。

## 2. 获取正确的 macOS 安装器

固定验证版本是 **26.7.3 / 25G342**。从 Apple 官方来源获取你有权使用的完整安装器，参考 [Apple 制作可引导安装器说明](https://support.apple.com/101578) 和 [Dortania 安装指南](https://dortania.github.io/OpenCore-Install-Guide/)。

在可用的 macOS 上可以先查看 Apple 当前提供的版本：

```sh
softwareupdate --list-full-installers
```

只有列表确实提供 26.7.3 时才尝试：

```sh
softwareupdate --fetch-full-installer --full-installer-version 26.7.3
```

Apple 可能不再提供这个旧版本，因此现在就单独保留自己合法获得的安装器。仓库不包含安装镜像。其它 macOS 版本尚未验证；不要下载当前最新版后直接套用旧驱动。新系统内核集合必须在目标系统本地生成，不能从这台机器复制过去。

制作安装盘会清空你选中的 U 盘。根据 Apple 文档确认安装器应用名称和 U 盘卷名，再运行安装器内的 `createinstallmedia`；此处不提供带固定盘符的擦盘命令。

## 3. 准备有个人身份的 EFI

需要 Python 3.9 或更新版本。macOS 提示开发工具缺失时先安装 Command Line Tools（`xcode-select --install`）。

公开 EFI 缺少三个需要自己取得的组件，见 [组件说明](COMPONENTS.md)。准备一个包含相同文件的 `EFI` 文件夹，脚本会按 SHA-256 核对。它不会从网络随意下载替代版本。

原机可以从私人备份恢复自己的 SMBIOS；另一台机器使用 [GenSMBIOS](https://github.com/corpnewt/GenSMBIOS) 生成 `MacBookPro16,1` 身份，不要使用真实 Mac 的序列号或公开共享序列号。

在仓库根目录运行，示例路径请换成自己的：

```sh
python3 scripts/prepare-efi.py \
  --supplement-from /path/to/your/EFI \
  --identity-from /path/to/your/EFI/OC/config.plist \
  --profile install --output build/EFI-install

python3 scripts/prepare-efi.py \
  --supplement-from /path/to/your/EFI \
  --identity-from /path/to/your/EFI/OC/config.plist \
  --profile rescue --output build/EFI-rescue
```

如果是新身份，可改用 `--identity-json /path/to/identity.json`。JSON 格式：

```json
{
  "SystemSerialNumber": "填写自己的序列号",
  "MLB": "填写自己的17位MLB",
  "SystemUUID": "填写自己生成的UUID",
  "ROM": "填写自己的12位十六进制ROM"
}
```

示例中的中文不是可用身份。生成后的配置含私人标识，保存在忽略的 `build/` 中，不要提交到 GitHub。

`install` 保持现用内核配置；系统图形服务未安装时仍通过固件基础显示进入系统。`rescue` 额外禁用 PhxBringup，并删除旧 `phxfb-boot` NVRAM 变量，供图形故障时恢复。救援配置是本次生成的应急方案，尚未进行物理 U 盘启动测试，不能代替自己已有的可启动救援盘。

把 `build/EFI-install` 的内容放进安装 U 盘 EFI 分区的 `EFI` 目录，最终应为 `EFI/BOOT/BOOTx64.efi`、`EFI/OC/config.plist`，避免多套一层 `EFI/EFI`。另一个 U 盘保存自己的可启动救援 EFI。只用启动菜单选择 U 盘测试，不先覆盖内置引导。

## 4. 安装并进入基础系统

保持 USB-C → USB-C 直连显示器，使用已确认的 BIOS 设置，从 UEFI 菜单选择安装 U 盘。安装过程中多次重启，每次选实际安装目标对应的 macOS Installer / 系统卷。完成后先确认基础显示、键鼠和目标磁盘正常。

本机 AMD 内核补丁固定为 **8 核**。不要给不同核心数或不同平台直接复用。补丁依据与原理见 [AMD Vanilla](https://github.com/AMD-OSX/AMD_Vanilla)。安装 U 盘、Recovery 联网、磁盘抹除和首次 Setup Assistant 尚未在此次整理中重新走完。

## 5. 恢复系统里的显卡运行环境

仅有 EFI 不会恢复 Metal 插件、PhxAccel、GPU 固件和开机服务。

先组装固定上游包和本仓库已验证改动：

```sh
python3 scripts/prepare-runtime.py --output build/runtime
```

离线使用已保存的上游 ZIP：

```sh
python3 scripts/prepare-runtime.py \
  --upstream-zip /path/to/nullarc-0.4.0-alpha.zip \
  --output build/runtime
```

ZIP SHA-256 必须为 `dcfeaa04917719683487b24259933b6ea84513a840cc862a68cd91205af47bbb`。大型未修改依赖从这个固定包取得；只覆盖现用 Metal 可执行文件和配套启动工具，不采用尚未验证的新版解码插件。

先检查，再执行安装：

```sh
bash scripts/install-runtime.sh --check build/runtime
sudo bash scripts/install-runtime.sh --apply build/runtime
```

`--check` 检查归档完整性及系统 / 内核版本，不写系统。`--apply` 先运行上游安装前检查，再把旧 GPU 目录、插件、PhxAccel、LaunchDaemon 和原 AuxKC 保存到 `/Library/Application Support/GFlipHackintoshBackups/` 下的私人备份，然后安装，重建目标系统的 AuxKC。首次仅启用受控应用加速，不主动接管桌面。**脚本不触发重启。**

本驱动组合使用放宽的 SIP / AMFI 设置，现用配置含 `amfi=0x80`、`amfi_get_out_of_my_way=0x1`、`-amfipassbeta`，`csr-active-config=7F080000`，`SecureBootModel=Disabled`。这会降低系统的代码校验保护；受 DRM 和签名校验影响的应用可能异常。它们是此图形方案的真实代价，详见 [上游安装说明](https://github.com/luuumi-dev/nullarc/blob/e1bbe9d0bd872786c25cec5cfe0c41432ed5e4c7/INSTALL.md)。

保存工作后手动重启。检查：

```sh
tail -60 /var/log/phxboot.log
ioreg -r -c PhxBringup -l -w0
ioreg -r -c NMXAccel -d0
bash scripts/desktop-gpu.sh --status
```

期望 PhxBringup 为 build 48、日志完成初始化、`NMXAccel` 存在、没有反复触发保护重启。出错先按 [故障处理](TROUBLESHOOTING.md) 回退，不强行开启桌面。

## 6. 最后启用桌面加速

按 [nullarc 说明](https://github.com/luuumi-dev/nullarc/blob/e1bbe9d0bd872786c25cec5cfe0c41432ed5e4c7/INSTALL.md) 处理登录阶段：GPU 桌面路径在登录窗口可能黑屏，上游要求先开启自动登录。自动登录会让本机登录保护变弱；不接受这个取舍时保留基础显示模式。本机没有验证 FileVault 与此方案组合。

确认前一步正常，再运行：

```sh
sudo bash scripts/desktop-gpu.sh --arm
```

它先检查布局与配套工具，再设置下次启动的桌面标记，不即时重启或重启 WindowServer。保存工作后手动重启；首次安装可能需要按上游流程再重启一次，不能用重启次数替代日志和状态检查。

## 7. 恢复当前使用习惯

- 在“显示器”中确认物理 3840×2160，界面看起来像 1920×1080（2× HiDPI）；无需把软件缩放或虚拟显示当作真实 4K。
- 在电源设置中暂时关闭自动系统睡眠与自动熄屏。原机的保护设置还包括 `disablesleep=1`；此措施没有修复唤醒。
- Wi-Fi 不联网时按 [问题记录](FIXES.md) 新建网络位置，重新连接自己的网络，不导入原机的网络偏好或钥匙串。
- 音箱优先使用已验证的蓝牙方式。USB 破音仍待修复。
- 关闭 macOS 自动大版本 / 小版本安装，避免系统与驱动错配。原机额外禁用更新服务和安全配置自动更新是个人取舍，不作为社区默认安装步骤，也没有在新脚本中自动执行。

## 8. 验收后再固定到内置 EFI

从 U 盘完成数次冷启动和重启，逐项验收下表，再备份内置 EFI 并手动复制。保留 Windows / Linux 引导目录，不覆盖整个多系统 EFI 分区。

- [ ] 系统版本与 build 完全匹配。
- [ ] CPU 8 核 16 线程，磁盘型号正确。
- [ ] USB-C 4K 60Hz，1920×1080 HiDPI。
- [ ] `PhxAMDFB`、`NMXAccel` 存在，`debug.nvaccel_iop=1`。
- [ ] `debug.nvaccel_iop_ok` 随桌面变化增长，`debug.phx_hang_kills=0`。
- [ ] build 48 内核及配套工具一致，没有额外保护性重启。
- [ ] Wi-Fi 重新联网并在重启后保留，蓝牙音箱播放正常。
- [ ] 了解睡眠、硬解、HDMI / DP、多屏、USB 音频和残影的限制。

本次新生成的辅助脚本做了静态检查和离线组装验证，没有在当前工作中的系统上重复执行安装或主动触发 GPU 初始化。安装脚本整体及全新安装仍需后续实机验证。
