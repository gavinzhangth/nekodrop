# 交接

这台 Dell 已通过硬件标识采集和还卡。原厂驱动在线时可运行 `build\iwxradio\winawdl_radio.exe --identify-mtl` 查看已有记录。下次换驱动将使用独立 KMDF 包启动 API 89 并取得 ALIVE v6 和 SKU。用 `scripts/build-kdriver.ps1 -FirmwareAliveOnly` 构建，用 `scripts/mtl-hardware-probe.ps1 -CheckFirmwareAlivePackage` 核对签名。当前本地包的内核签名校验失败，固件启动、DMA 停机和本轮还卡待实机验证。普通安装器仍拒绝接管 MA。后续按改动范围验证。[实机操作及恢复](MTL-RECOVERY.md#首次固件启动的实机窗口)

在 `feature/meteor-lake-7e40` 工作，起点 `051c038`。先读 [移植调查](PORTING-MTL.md)、[进度](MTL-TODO.md)、[测试记录](MTL-TESTING.md) 和 [恢复方案](MTL-RECOVERY.md)。2026-11-27 机主授权把开发分支同步至个人 fork `gavinzhangth/nekodrop`。公开范围为受版本控制的移植成果。上游 PR 仍需实机验证和另行授权。

参考文件在忽略目录 `third_party/{linux-mtl,mtl-references,ForbiddenItlwm,linux-firmware-mtl}`。原厂驱动备份在 `build/mtl-recovery` 和机主选定的移动盘。可自主编译、读取公共资料和运行离线用例。实机测试按阶段说明风险和恢复方法，取得机主同意后执行。原厂 Intel 24.70.0.3 精确匹配 MAG_GfP2 安装节，Windows 报告固件 95.63。2026-11-30 UMDF 实测 MA-B0 / GF-A0、CDB=0，Intel 还卡与联网验收通过。[实测记录](MTL-TESTING.md)

已将个人 fork 的主线 `4b8e81e` 合入开发分支，原移植提交仍在历史中。合并保留 Bz 的寄存器、收发描述符、MLD 和停止设备的路径。PNVM 共用同一个解析器，覆盖外部文件和新版 Bz/Gl 固件内嵌的 TLV 74。

发行版通过 UMDF 代理和用户态 `iwxradio` 驱动 Intel 卡。服务接管设备后，`IwxDevice::open` 先调用 `identify` 读取 CSR_HW_REV 和 CSR_HW_RF_ID。早期 AX211 的上游提交 `f24637b` 根据初始化日志修正了通知组和传输参数。7E40 首次测试用同一 regproxy 的独立 UMDF 构建，在 D0 采集标识并使用 iwxradio 的 MA 解码器。普通服务的 MA 接管仍关闭。[项目适配指南](docs/ADDING-A-CARD.md) · [发行版架构](docs/HOW-IT-WORKS.zh-CN.md)

离线复现使用 `scripts/fetch-deps.ps1`、`scripts/fetch-mtl-firmware.ps1` 和 `scripts/build-radio.ps1 -TestMeteorLake`。UMDF 探测包用 `driver/regproxy/build.ps1 -MeteorLakeProbe` 构建，KMDF 探测包用 `scripts/build-kdriver.ps1 -HardwareProbeOnly` 构建。还卡后 `winawdl_radio.exe --identify-mtl` 可读取持久记录，`--decode-mtl 7e40 441 2010d000` 可离线重放。下一次硬件测试的目标为 API 89 固件启动、ALIVE 和平台 SKU，需单独批准。[恢复方案](MTL-RECOVERY.md)

2026-11-28 机主授权将队列、监听、接收解析和 Windows 只读探测改动同步到个人 fork 的 `feature/meteor-lake-7e40` 分支。2026-11-30 的实机授权范围是一次 UMDF 标识采集、还卡和清理本轮信任。
