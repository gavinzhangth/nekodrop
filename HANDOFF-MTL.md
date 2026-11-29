# 交接

在 `feature/meteor-lake-7e40` 工作，起点 `051c038`。先读 [移植调查](PORTING-MTL.md)、[进度](MTL-TODO.md)、[测试记录](MTL-TESTING.md) 和 [恢复方案](MTL-RECOVERY.md)。2026-11-27 机主授权把开发分支同步至个人 fork `gavinzhangth/nekodrop`。公开范围为受版本控制的移植成果。上游 PR 仍需实机验证和另行授权。

参考文件在忽略目录 `third_party/{linux-mtl,mtl-references,ForbiddenItlwm,linux-firmware-mtl}`。原厂驱动备份只在 `build/mtl-recovery`，未进入版本库。可自主编译、读取公共资料和运行离线用例。绑定设备、管理员硬件测试、CSR、DMA、固件启动或可能断网的变更需单独解释风险、恢复方法并取得同意。2026-11-28 原厂 Intel 24.70.0.3 精确匹配 MAG_GfP2 安装节，Windows 报告固件 95.63。本机 MAC 步进、RFID 和平台 SKU 仍缺少直接证据。恢复包已更新，见 MTL-RECOVERY.md。

已将个人 fork 的主线 `4b8e81e` 合入开发分支，原移植提交仍在历史中。合并保留 Bz 的寄存器、收发描述符、MLD 和停止设备的路径。PNVM 共用同一个解析器，覆盖外部文件和新版 Bz/Gl 固件内嵌的 TLV 74。

发行版通过 UMDF 代理和用户态 `iwxradio` 驱动 Intel 卡。服务接管设备后，`IwxDevice::open` 先调用 `identify` 读取 CSR_HW_REV 和 CSR_HW_RF_ID。早期 AX211 的上游提交 `f24637b` 根据初始化日志修正了通知组和传输参数。7E40 首次测试用同一 regproxy 的独立 UMDF 构建，在 D0 采集标识并使用 iwxradio 的 MA 解码器。普通服务的 MA 接管仍关闭。[项目适配指南](docs/ADDING-A-CARD.md) · [发行版架构](docs/HOW-IT-WORKS.zh-CN.md)

离线复现使用 `scripts/fetch-deps.ps1`、`scripts/fetch-mtl-firmware.ps1` 和 `scripts/build-radio.ps1 -TestMeteorLake`。UMDF 探测包用 `driver/regproxy/build.ps1 -MeteorLakeProbe` 构建，KMDF 探测包用 `scripts/build-kdriver.ps1 -HardwareProbeOnly` 构建。`scripts/mtl-hardware-probe.ps1` 默认查看绑定和既有记录，`-SelfTest` 模拟事务。下一步是按恢复方案明确批准签名、必要的本地信任和一次短暂断网。采集脚本显式选择 `-Transport UMDF`。本机还没有原始 CSR 采样。[恢复方案](MTL-RECOVERY.md)

2026-11-28 机主授权将队列、监听、接收解析和 Windows 只读探测改动同步到个人 fork 的 `feature/meteor-lake-7e40` 分支。这个分支用于跟踪离线开发；首次实机绑定仍需单独批准。
