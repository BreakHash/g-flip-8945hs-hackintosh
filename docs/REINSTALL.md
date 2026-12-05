# 给以后重装的自己

最后整理：2026-12-05。先确认要恢复哪一个日期的配置，再备份和重装。**最新显卡仍是单次试启状态，不能把“当前能显示”当作永久启用已经验证。**

## 保留两份私人备份

- `hackintosh-private-20261201/G-FLIP-private-reinstall-20261201.zip`：12 月 1 日的完整历史 EFI、已离线组装的旧显卡运行环境和文档。
- `hackintosh-private-20261205/G-FLIP-private-backup-20261205.zip`：12 月 5 日现用 EFI、系统显卡文件、GPU / 视频目录、RyzenHV 系统工具、启动服务和当日仓库资料。属于当前状态留档，包含已消费的单次流程资料，不是可重放授权的稳定安装包。

两份都含个人身份或路径，不公开上传；连同 SHA256SUMS 私人校验文件再复制到外置盘。另存自己合法取得的 macOS 26.7.3 / 25G342 完整安装器、重要数据、应用配置和钥匙串。仓库和 EFI 不能替代数据备份。

用 macOS `ditto -x -k /path/to/archive.zip /path/to/new-folder` 解压，以保留 Vulkan loader 等符号链接。目标应是新目录。

## 当前建议的恢复顺序

| 次序 | 操作 | 验收 |
| --- | --- | --- |
| 1 | 校验归档，保存已有可启动救援盘 | 文件完整，原始备份未覆盖 |
| 2 | 核对物理磁盘和多系统分区 | 不照抄旧 disk0 / disk1，不格式化整块多系统盘 |
| 3 | 安装固定版本系统 | macOS 26.7.3 / 25G342 |
| 4 | 先准备当前日期的基础显示 / 救援 EFI | 自己的 SMBIOS，PhxBringup 禁用，显示 OpenCore 菜单 |
| 5 | 恢复网络并单独恢复 RyzenHV / Docker | 固定 0.7.8 与 4.97.0，实际 guest 和容器通过 |
| 6 | 按对应日期审核显卡文件和启动策略 | 内核 UUID、Metal、Mesa、解码器和服务互相匹配 |
| 7 | 显卡继续采用明确批准的单次验证流程 | 不重放旧 token，不直接复制 m2 / NVRAM 授权状态 |
| 8 | 完成重启、实际播放和长期观察后再考虑永久启用 | 未通过前保留基础显示和另一份救援盘 |

生成最新参考的保守配置（路径换成自己的）：

```sh
python3 scripts/prepare-efi.py --snapshot 2026-12-05 --profile rescue \
  --supplement-from /path/to/private-backup/EFI-current \
  --identity-from /path/to/private-backup/EFI-current/OC/config.plist \
  --output build/EFI-rescue-20261205
```

这个配置移除了依赖原机旧备份的恢复工具，禁用 PhxBringup 并显示菜单，尚未实际进行 U 盘启动验证。应优先保留自己已有的可启动救援盘。最新参考不提供自动生成图形安装 / 永久 arm 配置的入口。

## 显卡恢复最容易漏掉的部分

单有 EFI 不能恢复系统里的 PhxAccel、Metal、Mesa、视频依赖、固件和开机服务。反过来，复制整个 GPU 目录和旧启动状态也不能安全重放一次性启动。

12 月 1 日和 5 日的内核都可能报告 build 48，但 UUID 不同。旧 `install-runtime.sh` / `desktop-gpu.sh --arm` 现在会拒绝新内核和新启动策略，避免混装。历史安装步骤见 [INSTALL.md](INSTALL.md)，最新修正范围见 [UPDATE-20261205.md](UPDATE-20261205.md)。

不要从旧系统复制 Boot / System / Auxiliary kernel collections；在目标系统恢复匹配 kext 后本地生成。不要同时换系统、BIOS、OpenCore、Metal 和 Mesa。当前数据尚不能证明睡眠、4K 视频花屏和长期资源回收都已经修好。

本次只验证备份、配置生成和仓库完整性，没有抹盘重装或物理救援启动。首次真正从空盘完成后，再把系统 build、对应归档哈希和验收结果补进仓库。
