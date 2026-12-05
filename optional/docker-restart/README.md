# HyperKit PID 维护

`hyperkit-pid-guard.c` 是本机已部署并通过重启验证的原始源码；`prepare-agent.py` 是新整理的通用准备工具，只编译到指定输出目录并生成当前用户的 plist，不安装或启动。

完整步骤与限制见 [Docker / RyzenHV 文档](../../docs/DOCKER-RYZENHV.md)。当前原机已安装维护程序，避免重复部署两个 Agent。生成的个人路径不提交到仓库。
