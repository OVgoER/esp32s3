# ESP32S3智能姿态传感器需求文档

## 项目概述

ESP32S3智能姿态传感器是一款专为云台姿态监测设计的低功耗物联网设备。该传感器集成ESP32S3主控芯片和MPU6050六轴IMU传感器，采用小型化电池供电设计，具备智能多级电源管理和标准BLE通信功能。

### 核心功能
- **智能唤醒机制**：基于MPU6050运动检测的自动唤醒
- **多级睡眠管理**：Deep-sleep、Active、Connected三状态的智能切换
- **标准BLE通信**：作为外设设备与上位机建立稳定连接
- **超低功耗设计**：基于ESP32S3官方文档的能耗优化策略

### 技术规格
- **主控芯片**：ESP32S3
- **IMU传感器**：MPU6050（I2C接口）
- **通信协议**：Bluetooth Low Energy (BLE)
- **供电方式**：小容量锂电池
- **工作模式**：间歇性工作，长期待机

## 需求

### 需求 0 - ESP-IDF开发环境验证

**用户故事：** 作为开发者，我希望在开始任何开发和测试工作前验证ESP-IDF环境是否正确安装和配置，以便确保项目能够正常编译、烧录和调试。

#### 验收标准

1. WHEN 开始项目开发前 THEN 开发者 SHALL 验证ESP-IDF版本：执行`idf.py --version`确认版本≥v5.0
2. WHEN 验证工具链安装 THEN 开发者 SHALL 检查交叉编译器：执行`xtensa-esp32s3-elf-gcc --version`确认工具链可用
3. WHEN 验证环境变量配置 THEN 开发者 SHALL 确认IDF_PATH设置：
   - Windows: 执行`echo %IDF_PATH%`
   - Linux/macOS: 执行`echo $IDF_PATH`
4. WHEN 验证Python环境 THEN 开发者 SHALL 检查ESP-IDF Python包：
   - Windows: 执行`python -m pip list | findstr esp`
   - Linux/macOS: 执行`python -m pip list | grep esp`
5. WHEN 环境变量未正确设置 THEN 开发者 SHALL 运行ESP-IDF环境脚本：
   - Windows: 执行`%userprofile%\esp\esp-idf\export.bat`
   - Linux/macOS: 执行`. $HOME/esp/esp-idf/export.sh`
6. WHEN 使用Kiro开发环境 THEN 开发者 SHALL 在每次打开终端时执行完整的环境配置序列：
   - 首先执行：`& 'c:\Users\zjy\.kiro\extensions\espressif.esp-idf-extension-1.10.2-universal\export.ps1'`
   - 然后执行：`F:\Espressif\frameworks\esp-idf-v5.4.2\export.ps1`
   - 确认环境变量IDF_PATH、PATH等正确设置
   - 验证`idf.py --version`命令可正常执行并显示ESP-IDF v5.4.2
7. WHEN 工具链或Python包缺失 THEN 开发者 SHALL 重新安装ESP-IDF：
   - 重新运行ESP-IDF安装程序
   - 执行`python -m pip install -r %IDF_PATH%\requirements.txt`
8. WHEN 验证项目编译环境 THEN 开发者 SHALL 执行测试编译：
   - 在项目目录执行`idf.py build`
   - 确认编译过程无错误完成
9. WHEN 验证烧录环境 THEN 开发者 SHALL 检查串口连接：
   - 执行`idf.py -p [PORT] flash`测试烧录功能
   - 确认能够成功连接ESP32S3设备

#### ESP-IDF环境故障排除指南

**常见问题及解决方案：**

1. **"idf.py: command not found"错误**
   - 原因：ESP-IDF环境变量未设置
   - 解决：运行对应平台的export脚本

2. **"xtensa-esp32s3-elf-gcc: No such file"错误**
   - 原因：交叉编译工具链未安装或路径错误
   - 解决：重新安装ESP-IDF或检查PATH环境变量

3. **Python包导入错误**
   - 原因：ESP-IDF Python依赖包未安装
   - 解决：运行`python -m pip install -r $IDF_PATH/requirements.txt`

4. **编译错误"No such file or directory: 'sdkconfig'"**
   - 原因：项目配置文件缺失
   - 解决：运行`idf.py menuconfig`生成配置文件

5. **串口权限错误(Linux/macOS)**
   - 原因：用户无串口设备访问权限
   - 解决：将用户添加到dialout组：`sudo usermod -a -G dialout $USER`

### 需求 1 - 硬件接口与初始化配置

**用户故事：** 作为系统开发者，我希望正确配置硬件接口和初始化参数，以便传感器能够与MPU6050 IMU和其他外设建立可靠通信。

#### 验收标准

1. WHEN 系统启动初始化 THEN 系统 SHALL 配置I2C接口：SDA连接GPIO8，SCL连接GPIO9
2. WHEN 配置I2C通信 THEN 系统 SHALL 设置通信频率为400kHz以获得最佳性能
3. WHEN 配置中断接口 THEN 系统 SHALL 将MPU6050的INT引脚连接到GPIO4（RTC GPIO）
4. WHEN 配置状态指示LED THEN 系统 SHALL 配置绿色LED(GPIO15)、黄色LED(GPIO16)、红色LED(GPIO17)
5. WHEN 验证硬件连接 THEN 系统 SHALL 读取MPU6050的WHO_AM_I寄存器确认设备ID为0x68
6. WHEN 硬件初始化失败 THEN 系统 SHALL 通过LED指示错误状态并停止运行

### 需求 2 - 基于ESP32S3官方文档的多级睡眠电源管理

**用户故事：** 作为用户，我希望传感器采用ESP32S3官方推荐的智能多级睡眠策略，以便在保证快速响应的同时实现最长的电池续航时间。

#### 验收标准

1. WHEN 云台长时间静止不动 THEN 系统 SHALL 进入Deep-sleep模式实现最低功耗
2. WHEN 配置Deep-sleep模式 THEN 系统 SHALL 使用DSLP_ULTRA_LOW子模式获得超低功耗
3. WHEN Deep-sleep状态运行 THEN 系统 SHALL 仅保持EXT0唤醒源（GPIO4）和RTC控制器
4. WHEN 配置电源域管理 THEN 系统 SHALL 使用esp_sleep_pd_config()断电所有非必要域
5. WHEN 系统首次上电完成初始化 THEN 系统 SHALL 立即进入Deep-sleep等待运动唤醒
6. WHEN Deep-sleep被唤醒 THEN 系统 SHALL 将唤醒次数和原因记录到RTC_DATA_ATTR变量

### 需求 3 - 基于MPU6050官方文档的精确运动检测

**用户故事：** 作为用户，我希望传感器采用MPU6050的硬件运动检测功能，以便实现精确的姿态变化检测和可靠的智能唤醒机制。

#### 验收标准

1. WHEN 初始化MPU6050运动检测 THEN 系统 SHALL 配置加速度计量程为±4g（寄存器0x1C，AFS_SEL=1）
2. WHEN 配置运动阈值 THEN 系统 SHALL 使用寄存器0x1F(MOT_THR)设置动态阈值
3. WHEN 系统处于Deep-sleep状态 THEN 系统 SHALL 设置高灵敏度阈值77 LSB（对应0.3G@±4g）
4. WHEN 系统处于Active状态监测 THEN 系统 SHALL 设置低灵敏度阈值4 LSB（对应0.015G@±4g）
5. WHEN 配置运动持续时间 THEN 系统 SHALL 使用寄存器0x20(MOT_DUR)设置为15ms避免误触发
6. WHEN 启用运动中断功能 THEN 系统 SHALL 配置寄存器0x38(INT_ENABLE)的MOT_EN位
7. WHEN 配置中断引脚特性 THEN 系统 SHALL 设置寄存器0x37(INT_PIN_CFG)为低电平有效输出
8. WHEN 处理运动中断 THEN 系统 SHALL 读取寄存器0x3A(INT_STATUS)清除中断标志
9. WHEN 优化功耗配置 THEN 系统 SHALL 关闭陀螺仪（寄存器0x6C，STBY_XG/YG/ZG=1）
10. WHEN 启用运动检测 THEN 系统 SHALL 配置寄存器0x69(MOT_DETECT_CTRL)启用XYZ三轴检测

### 需求 4 - 智能三状态睡眠管理与状态机

**用户故事：** 作为用户，我希望系统采用简洁高效的三状态管理机制，以便在保证系统可靠性和快速响应的同时实现最优的能耗控制。

#### 验收标准

**4.1 DEEP_SLEEP状态（超低功耗静止状态）**
1. WHEN 云台长时间静止不动 THEN 系统 SHALL 进入Deep-sleep模式实现最低功耗
2. WHEN Deep-sleep模式运行 THEN 系统 SHALL 仅保持MPU6050运动中断唤醒功能
3. WHEN 运动中断触发唤醒 THEN 系统 SHALL 立即切换到ACTIVE状态并记录唤醒原因

**4.2 ACTIVE状态（活跃广播状态）**
4. WHEN 检测到运动唤醒 THEN 系统 SHALL 启动BLE广播服务并配置低灵敏度运动检测
5. WHEN ACTIVE状态初始阶段 THEN 系统 SHALL 使用100ms高频广播间隔以快速被发现
6. WHEN ACTIVE状态运行3秒后 THEN 系统 SHALL 降低广播频率至200ms间隔
7. WHEN ACTIVE状态运行6秒后 THEN 系统 SHALL 进一步降低广播频率至500ms间隔
8. WHEN ACTIVE状态运行9秒后 THEN 系统 SHALL 降低至最低广播频率1000ms间隔
9. WHEN 上位机发起BLE连接 THEN 系统 SHALL 接受连接并立即切换到CONNECTED状态
10. WHEN ACTIVE状态期间检测到新运动 THEN 系统 SHALL 重置12秒活动计时器并恢复100ms高频广播
11. WHEN 12秒内无运动且无连接请求 THEN 系统 SHALL 返回DEEP_SLEEP状态

**4.3 CONNECTED状态（蓝牙连接状态）**
9. WHEN BLE连接成功建立 THEN 系统 SHALL 保持完全唤醒状态并停止广播
10. WHEN CONNECTED状态运行 THEN 系统 SHALL 停用所有睡眠机制但保持BLE连接监测
11. WHEN 检测到BLE连接失效 THEN 系统 SHALL 区分意外失连和主动断开两种情况

**4.4 连接异常处理与重连机制**
12. WHEN 连接意外中断（信号丢失/超时） THEN 系统 SHALL 返回ACTIVE状态重新开始广播
13. WHEN 返回ACTIVE状态后 THEN 系统 SHALL 启动5秒的快速重连窗口（200ms广播间隔）
14. WHEN 快速重连窗口内上位机重新连接 THEN 系统 SHALL 立即返回CONNECTED状态
15. WHEN 5秒快速重连窗口超时 THEN 系统 SHALL 返回DEEP_SLEEP状态
16. WHEN 上位机主动断开连接 THEN 系统 SHALL 立即返回DEEP_SLEEP状态

**4.5 状态转换优化与性能保证**
17. WHEN 进入DEEP_SLEEP状态 THEN 系统 SHALL 配置MPU6050高灵敏度阈值(77 LSB)
18. WHEN 进入ACTIVE状态 THEN 系统 SHALL 配置MPU6050低灵敏度阈值(4 LSB)
19. WHEN 执行状态切换 THEN 系统 SHALL 在100ms内完成所有硬件配置更改

### 需求 5 - 标准BLE外设通信与连接管理

**用户故事：** 作为用户，我希望传感器采用标准的BLE外设角色和GATT协议，以便上位机能够可靠地发现、连接并进行稳定的数据通信。

#### 验收标准

1. WHEN 系统进入ACTIVE状态 THEN 系统 SHALL 启动BLE外设广播服务
2. WHEN 配置BLE广播参数 THEN 系统 SHALL 使用设备名称"ESP32S3_IMU_SENSOR"和动态广播间隔
3. WHEN 设置广播内容 THEN 系统 SHALL 包含服务UUID、设备信息和电池电量指示
4. WHEN 上位机发起连接请求 THEN 系统 SHALL 接受连接并立即切换到CONNECTED状态
5. WHEN BLE连接成功建立 THEN 系统 SHALL 停止广播并初始化GATT服务和特征
6. WHEN GATT服务运行 THEN 系统 SHALL 支持IMU数据读取、配置写入和状态通知
7. WHEN BLE连接期间通信 THEN 系统 SHALL 实现双向数据传输和连接参数优化
8. WHEN ACTIVE状态12秒超时 THEN 系统 SHALL 停止广播并返回DEEP_SLEEP状态

### 需求 6 - 系统状态指示与开发调试支持

**用户故事：** 作为开发者，我希望通过LED指示灯和串口调试信息了解系统当前状态和运行情况，以便进行有效的调试、监控和故障排查。

#### 验收标准

1. WHEN 系统完成初始化 THEN 系统 SHALL 点亮黄色LED 2秒指示初始化成功
2. WHEN 运动中断触发唤醒 THEN 系统 SHALL 点亮绿色LED 1秒指示运动检测
3. WHEN ACTIVE状态运行期间 THEN 系统 SHALL 闪烁红色LED 0.5秒指示活跃状态
4. WHEN BLE连接成功建立 THEN 系统 SHALL 三色LED同步闪烁（1秒周期）指示连接状态
5. WHEN 系统状态发生变化 THEN 系统 SHALL 通过串口输出详细的调试信息
6. WHEN 输出调试信息 THEN 系统 SHALL 包含时间戳、状态名称、唤醒原因、计数器和电池电量
7. WHEN 发生错误或异常 THEN 系统 SHALL 通过LED闪烁模式和串口输出错误代码

### 需求 7 - 系统稳定性与异常处理机制

**用户故事：** 作为用户，我希望系统具备完善的异常处理和错误恢复机制，以便确保设备在各种异常情况下都能保持稳定可靠的运行。

#### 验收标准

1. WHEN MPU6050初始化失败 THEN 系统 SHALL 通过LED指示错误状态并停止运行避免异常行为
2. WHEN I2C通信发生错误 THEN 系统 SHALL 执行最多3次重试操作，失败后记录错误并重新初始化
3. WHEN BLE初始化失败 THEN 系统 SHALL 记录错误代码并继续运行其他功能
4. WHEN 系统发生异常重启 THEN 系统 SHALL 保持RTC_DATA_ATTR变量完整性并记录重启原因
5. WHEN 检测到电池电压过低 THEN 系统 SHALL 延长睡眠时间并降低运行频率以延长续航
6. WHEN 中断处理发生异常 THEN 系统 SHALL 清除所有中断标志并重新配置中断系统
7. WHEN 看门狗超时触发 THEN 系统 SHALL 记录超时原因并执行安全重启流程

### 需求 8 - 系统参数配置管理与动态调整

**用户故事：** 作为高级用户，我希望系统支持参数配置化和动态调整，以便根据不同应用场景优化系统性能和功耗表现。

#### 验收标准

1. WHEN 系统启动初始化 THEN 系统 SHALL 从NVS存储读取所有配置参数
2. WHEN 配置参数不存在 THEN 系统 SHALL 使用预定义的默认值并保存到NVS存储
3. WHEN BLE连接建立 THEN 系统 SHALL 支持通过GATT特征读取和写入配置参数
4. WHEN 配置参数更新 THEN 系统 SHALL 验证参数有效性并立即应用新配置
5. WHEN 配置参数包含 THEN 系统 SHALL 支持以下可配置项：
   - 运动检测阈值（Deep-sleep: 77 LSB，Active: 4 LSB）
   - 运动持续时间（默认15ms）
   - ACTIVE状态超时时间（默认12秒）
   - 广播间隔序列（默认100ms→200ms→500ms→1000ms）          
   - 广播频率切换时间点（默认3秒→6秒→9秒）
   - 快速重连窗口时间（默认5秒）
   - LED指示开关和持续时间
6. WHEN 参数配置错误 THEN 系统 SHALL 拒绝更新并返回错误代码
7. WHEN 恢复出厂设置 THEN 系统 SHALL 清除NVS存储并重置为默认参数

### 需求 9 - 基于ESP32S3官方文档的深度能耗优化

**用户故事：** 作为用户，我希望系统采用ESP32S3官方推荐的深度能耗优化策略和最佳实践，以便在保证功能完整性的前提下实现最长的电池续航时间。

#### 验收标准

1. WHEN 进入Deep-sleep模式 THEN 系统 SHALL 使用esp_sleep_pd_config()精确断电所有非必要电源域
2. WHEN 配置Deep-sleep功耗优化 THEN 系统 SHALL 启用CONFIG_ESP_SLEEP_FLASH_LEAKAGE_WORKAROUND减少flash漏电流
3. WHEN 管理RTC外设电源 THEN 系统 SHALL 仅在需要唤醒功能时保持ESP_PD_DOMAIN_RTC_PERIPH供电
4. WHEN 优化RTC内存使用 THEN 系统 SHALL 最小化RTC_DATA_ATTR变量数量以减少RTC_SLOW_MEM功耗
5. WHEN 配置ACTIVE状态功耗 THEN 系统 SHALL 使用esp_sleep_pd_config()优化各电源域状态
6. WHEN 配置MPU6050功耗 THEN 系统 SHALL 关闭温度传感器和陀螺仪以降低整体I2C功耗
7. WHEN 管理GPIO功耗 THEN 系统 SHALL 使用rtc_gpio_isolate()隔离未使用的RTC GPIO避免漏电流
8. WHEN BLE处于非连接状态 THEN 系统 SHALL 调用esp_bt_controller_disable()完全关闭蓝牙控制器
9. WHEN 系统进入任何睡眠模式前 THEN 系统 SHALL 调用esp_wifi_stop()确保Wi-Fi模块完全关闭
10. WHEN 配置睡眠唤醒源 THEN 系统 SHALL 仅启用必要的唤醒源以最小化RTC控制器功耗