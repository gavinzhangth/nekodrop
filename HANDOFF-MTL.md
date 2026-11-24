# 交接

在 `feature/meteor-lake-7e40` 工作，起点 `051c038`。先读 [移植调查](PORTING-MTL.md)、[进度](MTL-TODO.md)、[测试记录](MTL-TESTING.md) 和 [恢复方案](MTL-RECOVERY.md)。用户要求中文沟通，本地分阶段提交，禁止自动 push 或发 PR。

参考文件在忽略目录 `third_party/{linux-mtl,mtl-references,ForbiddenItlwm,linux-firmware-mtl}`。原厂驱动备份只在 `build/mtl-recovery`，未进入版本库。可自主编译、读取公共资料和运行离线用例。绑定设备、管理员硬件测试、CSR、DMA、固件启动或可能断网的变更需单独解释风险、恢复方法并取得同意。保留系统现有安全设置。实机证据目前只有 PnP、固件文件以外的硬件步进和平台 SKU 均未知。
