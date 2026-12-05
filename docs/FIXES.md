# 解决了什么，以及哪些仍有限制

本页主要对应 **2026-12-01 历史快照**。2026-12-05 的 EFI、RyzenHV / Docker 和单次显卡修正已另行留档，状态与限制见 [最新更新](UPDATE-20261205.md)。不要把历史验证当作最新候选的验证。

## AX200 不能正常联网

之前的网络配置把无线网卡作为 Ethernet 服务使用，旧网络位置存在异常。保留已经可加载的 ForbiddenItlwm，创建新的网络位置并切换后，重新连接 5GHz Wi-Fi，联网和重启保留都通过。

重装时一般不必导入旧网络配置。若驱动已加载、能看到网卡，但联网异常，可按 [Apple 网络位置说明](https://support.apple.com/105129) 在系统设置中创建新的网络位置，再连接自己的网络。需要终端操作时先记住原位置，再创建一个未使用的名字：

```sh
networksetup -getcurrentlocation
sudo networksetup -createlocation "Hackintosh Wi-Fi" populate
sudo networksetup -switchtolocation "Hackintosh Wi-Fi"
```

只有新位置正常时才保留它；回退时切回刚记下的原位置。不要复制本机的 SSID、密码、MAC 地址、network preferences 或钥匙串。连接速率和吞吐会受路由器、信道与环境影响；当时的一次测速不作为通用速度承诺。

当前只启用 `ForbiddenItlwm.kext`，旧 `AirportItlwm.kext` 条目禁用。不要同时开启两套 Wi-Fi 驱动。保留当前蓝牙固件、IntelBTPatcher 和 BlueToolFixup 组合；不要在恢复过程中混入新的 BTLEAdvFixup，它与 IntelBTPatcher 的关系见 [上游安装文档](https://github.com/retropineaple/ForbiddenItlwm/blob/main/docs/INSTALL.md)。本机没有验证 AirDrop、随航、通用控制或接力。

## 4K 屏幕模糊，实际只有 1440p

旧 HDMI 信号实际为 2560×1440，OpenCore GOP 没有提供 4K。软件改“看起来像”的分辨率、增加虚拟显示或单改 `Resolution=Max` 都没有解决真实信号分辨率。

最终采用 USB-C → USB-C 直连，实际输出 3840×2160 60Hz，再使用 1920×1080 HiDPI，文字清晰度问题得到解决。系统显示“内建显示器”或“Unknown Display”属于当前 framebuffer 上报方式，不能据此判断连接器。

4K 帧缓冲约 31.64MiB，原来的 PSP 引导保留位置会与它重叠。修正后的内核 / 工具组合保留前 32MiB 给 GOP，把 PSP 放到 34MiB，并在每次 GPU 初始化前检查 scanout、pitch、offset 和保留区。HDMI 4K、DP 预启动、多屏没有通过此验证。

## 从基础显示恢复 Metal 和桌面加速

EFI 启用 PhxBringup 只解决内核加载；还需要系统里的 PhxAccel、Metal 插件、Mesa RADV、GPU 固件和 `local.phxboot` 开机服务。完成配套安装、启动检查和桌面接管后，`PhxAMDFB`、`NMXAccel`、桌面帧计数和 4K GPU 像素校验通过。

现用插件包含上游 sRGB texture-view 修正。旧插件在特定 32 像素样例中出现 24 个错误，新插件在对应用例中为 0。它只证明相关用例通过，不能等同所有 Metal 应用、游戏或计算负载都兼容。

## WindowServer 崩溃及插件指针生命周期

曾出现 WindowServer 在 `nvmtl_buffer_sync_out` / `platform_memmove` 路径崩溃。针对 NoCopy 缓冲生命周期和地址复用做了修正，离线测试、隔离 GPU 测试及重启后的基础 4K 检查通过；当前使用的插件 SHA-256 为：

`64e4e0560c1424532b852a65777274a9eda2335e9c38f8f9407b0417b97576ce`

这项修正不能证明所有崩溃都已消除。长时间桌面稳定性、原触发动作和所有应用场景未完整复测，快速拖动窗口仍有短暂残影。

## iStat Menus 崩溃缓解

为主进程加入 `-iStat Menus`，必须放在 allowlist 的 `*` 前。还修正开机脚本中的列表生成位置，避免重启后被覆盖。短时间启动观察未见新崩溃，但这是绕过显卡路径，未修复 RADV 内部空指针，也未完成原操作的完整复测。

`mediaanalysisd`、`photoanalysisd` 和 `Spotlight` 也继续保持上游的 GPU 排除规则，避免已知不稳定计算路径。

## build 48 后出现额外一次重启

build 48 内核已经更新，旧 `phxctl` / `mesboot` 仍将准入检查写死为 build 34，GPU 初始化被拒绝，M2 保护随后关闭桌面加速并重启。记录中没有找到对应 kernel panic。

更换成与内核布局配对、明确接受 build 34 / 48 的工具后，2026-12-01 22:36 的启动恢复了 4K 桌面加速；22:39 的全 4K 校验为 0 / 8,294,400 错误像素。因此不能只拷贝新版内核而继续使用旧工具。

## 音频、睡眠和硬解

| 项目 | 已采取措施 | 真实结论 |
| --- | --- | --- |
| EDIFIER R19BT USB 断续 / 破音 | 换 USB-A 口、重启 USB 音频 / CoreAudio、试验缓冲大小 | 仍有播放破音；缓冲变更未被证实对实际客户端持续生效 |
| 蓝牙播放 | 改用音箱蓝牙模式 | 用户确认声音正常，是可用替代路径 |
| 睡眠后黑屏 | 关闭自动睡眠和自动熄屏，保留 `-phxbloff` | 唤醒未修复；该参数关闭背光处理，不能当作唤醒成功的证明 |
| 视频硬解 | VCN 相关 build 48 内核已编译并加载 | 只验证内核加载与 4K 显示；视频引擎未在此快照启用，未验证真实帧解码 |
| 系统更新 | 原机锁定自动更新及部分服务 | 用来维持版本组合，不提升驱动兼容性；也会停止部分安全更新 |

不会把音频服务重启成功、编译通过、显示“Metal 3”或 kext 能加载写成对应硬件功能已经完全正常。
