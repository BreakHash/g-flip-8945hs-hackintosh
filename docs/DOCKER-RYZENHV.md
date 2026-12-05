# RyzenHV、Docker 和 HyperKit 重启维护

这部分已在本机 G-FLIP / 8945HS / macOS 26.7.3 验证，不扩大为所有 AMD 电脑或其它 Docker 版本通过。

## 固定组合

| 项目 | 已使用的版本 / 设置 |
| --- | --- |
| RyzenHV | 0.7.8；[固定提交 4e28aba3](https://github.com/OverlordDev/ryzen-hypervisor.framework/tree/4e28aba35752fb792209599e3229eec06fa72d4d) |
| SVM | 16 个逻辑 CPU 可用；BIOS 需要允许 SVM |
| 引导参数 | `rhv_enable_svm=1 rhv_allow_users=1 rhv_hv=1` |
| Docker Desktop | Intel 版 4.97.0，build 244584，官方应用未修改 |
| Engine / 后端 | 29.9.2 / HyperKit |
| 验证 | VM / vCPU 生命周期、guest 实际执行、hello-world，以及重启 / 退出重开 |

完整原生虚拟化支持来自 [RyzenHV](https://github.com/OverlordDev/ryzen-hypervisor.framework)。从固定 `v0.7.8` 原包取得工具，按其文档在测试 EFI 中部署和运行 `rhv doctor`。不要只凭 `kern.hv_support` 的值判断虚拟机能否执行；本机有实际容器运行记录。没有在本机验证 Parallels、VMware、VirtualBox、嵌套虚拟化或长时间重负载。

最新 EFI 参考已含 RyzenHV 条目；原机私人备份还保留 `/usr/local/libexec/ryzenhv` 和相应 LaunchDaemon。恢复时先确认 SVM、固定版本和实际 guest 测试，再决定是否恢复系统级自启。这里不发布 Docker.app、虚拟磁盘、容器数据、登录凭据或个人 settings-store.json。

## 为什么要加 PID 维护

HyperKit 退出后可能留下 `hyperkit.pid`，下一次用排他方式创建同名文件时启动失败。只在电脑开机时清理一次不能覆盖 Docker 自己重启。

本次加的用户级维护程序监听进程退出与 PID 文件变化，按真实可执行文件判断记录是否仍属于正在运行的 HyperKit。它不会为了恢复 Docker 去杀其它进程，也不会改 Docker.app。源码见 [hyperkit-pid-guard.c](../optional/docker-restart/hyperkit-pid-guard.c)。

已有验证：保留实际活跃 HyperKit；删除不存在的 PID；识别被其它进程复用的 PID；忽略符号链接；保留异常内容；处理文件新建事件。实际两次重启及一次退出重开后，engine 和 hello-world 均通过，见 [证据摘要](../evidence/docker-2026-12-05.json)。本次整理没有再次重启现用 Docker。

## 为其它账号准备维护文件

当前原机已经安装相应维护程序，不要再安装第二份。以下供重装后或另一个账号使用，需要 macOS Command Line Tools：

```sh
python3 optional/docker-restart/prepare-agent.py --output build/docker-agent
```

这个命令只编译辅助程序并生成使用当前账号路径的 LaunchAgent，不安装、不启动，也不重启 Docker。生成的 plist 含自己的用户目录，留在 `build/` 中。

确认没有旧的同类维护 Agent 后，手动安装（不用 sudo）：

```sh
mkdir -p "$HOME/Library/Application Support/RyzenHV Maintenance" \
  "$HOME/Library/Logs/RyzenHV Maintenance" "$HOME/Library/LaunchAgents"
install -m 755 build/docker-agent/hyperkit-pid-guard \
  "$HOME/Library/Application Support/RyzenHV Maintenance/hyperkit-pid-guard"
install -m 644 build/docker-agent/io.github.breakhash.hyperkit-pidguard.plist \
  "$HOME/Library/LaunchAgents/io.github.breakhash.hyperkit-pidguard.plist"
launchctl bootstrap "gui/$(id -u)" \
  "$HOME/Library/LaunchAgents/io.github.breakhash.hyperkit-pidguard.plist"
```

这些命令会启用此账号的维护服务。路径针对 Docker 默认安装位置和 `Data/vms/0/hyperkit.pid`，移动了 Docker.app、使用非默认 VM 目录或其它虚拟化后端时不能直接照用。原机此前 Agent 的实际 label 可能与这个公共模板不同，卸载时以自己的已安装 plist 为准。

公共模板的卸载方式：

```sh
launchctl bootout "gui/$(id -u)/io.github.breakhash.hyperkit-pidguard"
rm "$HOME/Library/LaunchAgents/io.github.breakhash.hyperkit-pidguard.plist"
```

这只卸载 PID 维护，不卸载 RyzenHV 或 Docker。

## 更新偏好

原机已经固定 `DisableUpdate=true`、`AutoDownloadUpdates=false`，以维持已验证组合。重装后按 Docker 对应版本的设置核对，不要覆盖整份私人 settings-store.json。升级 Docker、改后端或换 RyzenHV 版本后需要重新验证；这些设置也意味着不会自动跟进更新，后续应安排手动维护。
