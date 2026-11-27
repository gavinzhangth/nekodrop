# 交接

在 `feature/meteor-lake-7e40` 工作，起点 `051c038`。先读 [移植调查](PORTING-MTL.md)、[进度](MTL-TODO.md)、[测试记录](MTL-TESTING.md) 和 [恢复方案](MTL-RECOVERY.md)。2026-11-27 机主授权把开发分支同步至个人 fork `gavinzhangth/nekodrop`。公开范围为受版本控制的移植成果。上游 PR 仍需实机验证和另行授权。

参考文件在忽略目录 `third_party/{linux-mtl,mtl-references,ForbiddenItlwm,linux-firmware-mtl}`。原厂驱动备份只在 `build/mtl-recovery`，未进入版本库。可自主编译、读取公共资料和运行离线用例。绑定设备、管理员硬件测试、CSR、DMA、固件启动或可能断网的变更需单独解释风险、恢复方法并取得同意。实机证据目前只有 PnP 和 DriverStore；本机 MAC/RF 步进及平台 SKU 均未知。

正常构建不会调用只读诊断入口。离线复现先运行 `scripts/fetch-mtl-firmware.ps1`、`scripts/build-radio.ps1 -TestMeteorLake`。真实影像和模拟报文都在 iwx_selftest 内测试。移植到更新的上游基线时，先对照 #81 和主线 Bz 的 MLD、内嵌 PNVM、命令响应和停止 DMA 路径，避免用本分支的旧基线覆盖较新的 BE200 实现。对这台机器，优先取得既有 Linux 日志中同一 PCI 设备的 MAC 修订值和实际固件名；A0、非 GF 或 CDB 结果需要重新选择移植目标。
