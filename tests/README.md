# 主机故障模拟测试

从 PowerShell 执行：

```powershell
./tests/run_host_selftests.ps1
# GCC 不在 PATH 时：
./tests/run_host_selftests.ps1 -Compiler 'D:/BaiduNetdiskDownload/MinGW/bin/gcc.exe'
```

测试直接编译实际模块源码，替换硬件接口：

- UART：发送完成回调丢失、HAL 中止失败限流、错误恢复、POSE 与 STATS 同时入队、DMA 缓冲区在队列满时保持不变。
- IMU：定时器回调不执行 I2C、自动探测到 0x69 后继续用该地址采样、丢回调超时恢复、BUSY 总线快速跳过、持续故障恢复限流、采样率统计。
- OLED：正常刷新、断开导致 NACK、SCL 持续低电平时有界返回、重新初始化后继续刷新。
- 原有 RunStopController 测试。

这些测试不访问目标板。OLED 每秒重试的主循环调度、实际 IMU 采样率、线路干扰下的恢复仍需实机验证。

实机验证时先观察静止状态下 OLED 的 IMU/HT/TC/TX 是否持续变化，以及 PC 是否同时收到 POSE 与 STATS；再验证外设短暂断开并恢复后，其他模块继续运行且故障模块能恢复。硬件断接应按模块电气要求操作。
