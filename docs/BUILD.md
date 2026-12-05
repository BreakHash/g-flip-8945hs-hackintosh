# 源码、补丁和构建范围

本页主要对应 **2026-12-01 历史快照**。2026-12-05 的 EFI、RyzenHV / Docker 和单次显卡修正已另行留档，状态与限制见 [最新更新](UPDATE-20261205.md)。不要把历史验证当作最新候选的验证。

安装和重装优先恢复固定二进制，不需要重新编译。源码留存用于以后排查、审核与继续适配，不能把编译通过当作硬件功能通过。

## 固定来源

| 内容 | 来源 |
| --- | --- |
| 主线基础 | [luuumi-dev/nullarc @ e1bbe9d0](https://github.com/luuumi-dev/nullarc/tree/e1bbe9d0bd872786c25cec5cfe0c41432ed5e4c7) |
| VCN 内核参考 | [96b2f8ff](https://github.com/luuumi-dev/nullarc/commit/96b2f8fffa3c80ad2e9bb926635c147d5c322174)，仅用于追踪来源，不代表此仓库启用了解码 |
| MacKernelSDK | [3f750085](https://github.com/acidanthera/MacKernelSDK/tree/3f750085caa17ec3a7880f11c11bf4f48cd6a164) |
| Vulkan-Headers | [d277a0a3](https://github.com/KhronosGroup/Vulkan-Headers/tree/d277a0a3cda9c682708c93279f0c72cd6b0ae3f3) |
| 未修改用户态运行库 | nullarc `v0.4.0-alpha` 的固定 ZIP，见 runtime-lock.json |

本仓库导出的补丁：

- `patches/stable-metal.patch`：当前已安装插件的指针生命周期修正及对应测试，相对于上面的主线提交。
- `patches/kernel48-layout.patch`：当前已加载 build 48 内核的变更，包括 4K 保留布局和未启用的 VCN 接口；不包含未安装的视频插件。
- `sources/nullarc/tools/phxctl/`：实际编译配套工具时使用的源码，含 build 34 / 48 准入与布局检查。
- `sources/nullarc/src/`：当前内核、稳定插件和原始 PhxAccel 源文件快照。不是完整上游仓库；缺失的公共依赖从固定上游提交取得。

## 在单独目录准备源码

不要在现用 EFI 或运行环境目录里编译：

```sh
git clone https://github.com/luuumi-dev/nullarc.git nullarc-rebuild
cd nullarc-rebuild
git checkout e1bbe9d0bd872786c25cec5cfe0c41432ed5e4c7
git apply /path/to/this-repo/patches/stable-metal.patch
git apply /path/to/this-repo/patches/kernel48-layout.patch
```

把 `sources/nullarc/tools/phxctl/` 中的源码复制到这个独立 checkout 的 `tools/phxctl/`，再核对差异。准备对应提交的 MacKernelSDK 和 Vulkan-Headers。

内核构建入口是 `src/phxbringup/build.sh <MacKernelSDK路径>`；插件和工具构建入口沿用上游源码及工具链。不同 Xcode、SDK、构建路径、签名和链接参数会改变 Mach-O UUID / 哈希，所以重新编译的结果不能直接宣称等于已验证二进制。

改动后至少运行相关离线测试和 sanitizer 检查，核对内核导入符号、代码签名与布局，再经救援启动路径做受控实机验证。本次没有为了归档重新编译并替换当前运行驱动。

## 如何理解留存的验证

历史修正已完成离线回归、指针生命周期 sanitizer、隔离 GPU 测试和重启后的基础显示检查，选取的结果在 [验证摘要](../evidence/verified-2026-12-01.json)。这次整理另外验证了：公开配置脱敏、文件哈希、补齐失败行为、运行环境离线组装、符号链接、安装前只读检查、补丁可应用性和文档链接。

这些检查不会启用 VCN、启动新的视频服务、切换当前显示模式、重启 WindowServer 或重新安装驱动。全新抹盘重装、实际 U 盘救援、长期稳定性与真实视频帧硬解仍没有在此次整理中验证。

对应 `DBG-109-2026-10-21` 的 ocvalidate 工具未能从官方固定版本发布中取得；本次执行的是 plist、现用文件和依赖关系检查，没有把它写成匹配版本 ocvalidate 通过。
