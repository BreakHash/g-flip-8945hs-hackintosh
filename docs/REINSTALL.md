# 给以后重装的自己

目标是恢复这次已经验证的组合，避免再次从一堆试验版里找正确文件。先保存完整私人离线包和自己的 macOS 安装器，再考虑重装。

## 重装前现在就存好

1. 仓库外 `hackintosh-private-20261201` 中的完整现用 EFI 导出和 `G-FLIP-private-reinstall-20261201.zip`。它含自己的序列号、UUID、ROM 及未公开的驱动，**只保存在自己控制的离线存储，不上传公开仓库或 issue**。
2. 私人包内的 `runtime/`、本仓库的文档和脚本、原始 `nullarc-0.4.0-alpha.zip`、对应 SHA256SUMS。
3. 自己合法取得的 macOS 26.7.3 / 25G342 完整安装器；Apple 日后未必还提供这个版本。
4. 正常启动时的 BIOS 设置照片、USB-C 连接方式、可启动救援 U 盘。
5. 数据备份。EFI 备份不包含个人文件、应用配置、钥匙串、Wi-Fi 密码或整个系统。

私人离线包保留原机身份，方便同一台电脑恢复 iCloud 等身份关联；换到另一台电脑时必须重新生成身份。私人包里的旧引导备份只用于排障，默认恢复应使用清单标明的当前 `EFI-current`。

## 下次按这个顺序

| 次序 | 做什么 | 通过条件 |
| --- | --- | --- |
| 1 | 校验私人包 SHA256SUMS、解压到另一块盘 | 归档完整，自己的文件仍在 |
| 2 | 按 INSTALL.md 制作安装盘和可回退引导 | 可以从 U 盘进入基础系统或安装器 |
| 3 | 核对安装目标和多系统分区 | 不依赖旧的 disk0 / disk1 编号 |
| 4 | 安装固定版本 macOS | `sw_vers` 为 26.7.3 / 25G342 |
| 5 | 从私人包恢复自己的 EFI，先通过 U 盘启动 | build 48 与自己的 SMBIOS 正确 |
| 6 | 对离线包的 `runtime` 运行安装检查和安装 | 系统内重新生成 AuxKC，不复制旧 KC |
| 7 | 先重启验证应用加速，再 arm 桌面并手动重启 | 日志完成，4K HiDPI 与桌面计数正常 |
| 8 | 重建自己的 Wi-Fi 连接，配对蓝牙音箱，关闭睡眠 | 网络和音频在重启后正常 |
| 9 | 多次启动通过后，手动固定到内置 EFI | 仍保留另一份救援引导 |

私人包的运行环境已离线组装好，可直接指定路径：

```sh
bash scripts/install-runtime.sh --check /path/to/private-package/runtime
sudo bash scripts/install-runtime.sh --apply /path/to/private-package/runtime
```

完整操作和验收仍以 [INSTALL.md](INSTALL.md) 为准。安装后保留 `phxboot` 的失败保护；不要因为它触发了一次回退就删除所有保护标记。

## 这几件事不要混着做

不要同时换系统版本、刷 BIOS、升级 OpenCore、换显卡插件和改内核。当前组合中：

- EFI 的 PhxBringup 是 build 48。
- `phxctl` / `mesboot` 是兼容 build 34 / 48 的配套版本。
- Metal 插件是 `64e4e056…` 的稳定性修正版本，不是尚未启用的新视频解码版本。
- `PhxAccel` 与 Mesa RADV 保持固定 `v0.4.0-alpha` 包中的版本。
- 运行时必须有 `display-layout-guard.py`，GOP 与 PSP 保留区不能重叠。

新组装脚本不是“已经成功重装一次”的证明。以后首次从空盘完成上述清单后，再把这条验证结果、系统 build 和对应文件哈希补充到仓库。
