# 跳过第二层 OpenCore 菜单

本机链路是 **rEFInd 第一层菜单 → OpenCore 第二层菜单 → macOS**。12 月 5 日将 `Misc.Boot.ShowPicker` 从 `true` 改成 `false`，保留 OpenCore 和第一层 rEFInd，减少第二层等待。用户已确认实际重启后直接进入 macOS。

这是菜单显示调整，不是删除 OpenCore，也不改变显卡、RyzenHV 或 macOS 分区。改动来源见已脱敏的最新 [config.plist](../snapshots/2026-12-05/EFI/OC/config.plist)。

需要菜单时，可在 OpenCore 阶段按 Escape / 0 调出，参见 [OpenCore 配置说明](https://github.com/acidanthera/OpenCorePkg/blob/master/Docs/Configuration.tex)。也可以从自己可启动的救援 EFI 把 `ShowPicker` 恢复为 `true`。

原机的私人备份保留原菜单设置和基于该机备份路径的恢复工具。公开配置删除了这个工具入口；它没有对应的完整私人备份就不能恢复。不要把公开模板里没有该入口理解为已经提供了可用的一键回退。

新的 `--profile rescue` 会强制显示菜单，便于选安装器 / Recovery，并禁用 PhxBringup。该生成配置经过离线结构检查，尚未实际用 U 盘启动验证。

已有 ocvalidate 1.0.8 对菜单修改前后均未报错；实际 OpenCore 是 `DBG-109`，这只是前后对比，不是对应版本验证器通过。
