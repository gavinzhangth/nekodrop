# 交接

在 `feature/meteor-lake-7e40` 工作，起点 `051c038`。先读 [移植调查](PORTING-MTL.md)、[进度](MTL-TODO.md)、[测试记录](MTL-TESTING.md) 和 [恢复方案](MTL-RECOVERY.md)。2026-11-27 机主授权把开发分支同步至个人 fork `gavinzhangth/nekodrop`。公开范围为受版本控制的移植成果。上游 PR 仍需实机验证和另行授权。

参考文件在忽略目录 `third_party/{linux-mtl,mtl-references,ForbiddenItlwm,linux-firmware-mtl}`。原厂驱动备份只在 `build/mtl-recovery`，未进入版本库。可自主编译、读取公共资料和运行离线用例。绑定设备、管理员硬件测试、CSR、DMA、固件启动或可能断网的变更需单独解释风险、恢复方法并取得同意。2026-11-28 原厂 Intel 24.70.0.3 精确匹配 MAG_GfP2 安装节，Windows 报告固件 95.63。本机 MAC 步进、RFID 和平台 SKU 仍缺少直接证据。恢复包已更新，见 MTL-RECOVERY.md。

已将个人 fork 的主线 `4b8e81e` 合入开发分支，原移植提交仍在历史中。合并保留 Bz 的寄存器、收发描述符、MLD 和停止设备的路径。PNVM 共用同一个解析器，覆盖外部文件和新版 Bz/Gl 固件内嵌的 TLV 74。

离线复现先按主线的 scripts/fetch-deps.ps1 准备依赖，再运行 scripts/fetch-mtl-firmware.ps1、scripts/build-radio.ps1 -TestMeteorLake 以及 scripts/build-kdriver.ps1 -HardwareProbeOnly。Windows 上运行 scripts/mtl-hardware-probe.ps1 可查看 Intel 当前绑定和既有探测记录。-SelfTest 只运行模拟事务。实机捕获需另行批准，并取得本机现行内核签名策略接受的包。普通功能驱动继续拒绝 MA。上游规则和 Windows 采集限制见 PORTING-MTL.md，首次绑定方案见 MTL-RECOVERY.md。

2026-11-28 机主授权将队列、监听、接收解析和 Windows 只读探测改动同步到个人 fork 的 `feature/meteor-lake-7e40` 分支。这个分支用于跟踪离线开发；首次实机绑定仍需单独批准。
