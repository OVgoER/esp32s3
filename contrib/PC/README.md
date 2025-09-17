# ESP32S3智能IMU传感器 BLE客户端

这个目录包含了与ESP32S3智能IMU传感器进行BLE通信的Python客户端代码。

## 文件说明

- `ESP32S3_BLE_Client.py` - 完整功能的BLE客户端，支持交互式控制
- `Quick_BLE_Test.py` - 快速测试脚本，用于验证BLE连接和数据接收
- `BLE.py` - 原始的BLE原型实现（参考）

## 环境要求

### Python版本
- Python 3.7 或更高版本

### 依赖库
```bash
pip install bleak
```

### 系统要求
- Windows 10/11 (支持蓝牙4.0+)
- macOS 10.12+ (支持蓝牙4.0+)
- Linux (需要BlueZ 5.43+)

## 使用方法

### 1. 快速测试连接

首先运行快速测试脚本来验证BLE连接：

```bash
python Quick_BLE_Test.py
```

这个脚本会：
- 扫描ESP32S3设备
- 建立BLE连接
- 接收30秒的IMU数据
- 显示连接和数据接收状态

### 2. 完整功能客户端

运行完整的BLE客户端：

```bash
python ESP32S3_BLE_Client.py
```

这个客户端提供交互式菜单，支持：
- 开始/停止IMU数据流
- 读取设备状态和配置
- 发送控制命令
- 实时显示IMU数据

## BLE通信协议

### 设备信息
- **设备名称**: `ESP32S3_IMU_SENSOR`
- **服务UUID**: `6E400001-B5A3-F393-E0A9-E50E24DCCA9E`

### 特征UUID
- **IMU数据**: `6E400002-B5A3-F393-E0A9-E50E24DCCA9E` (通知)
- **配置参数**: `6E400003-B5A3-F393-E0A9-E50E24DCCA9E` (读写)
- **状态信息**: `6E400004-B5A3-F393-E0A9-E50E24DCCA9E` (读取)
- **控制命令**: `6E400005-B5A3-F393-E0A9-E50E24DCCA9E` (写入)

### IMU数据包格式

IMU数据包采用小端序格式，总长度12字节：

```c
struct imu_data_packet {
    uint32_t timestamp;      // 时间戳 (4字节)
    int16_t accel_x;        // X轴加速度 (2字节)
    int16_t accel_y;        // Y轴加速度 (2字节)  
    int16_t accel_z;        // Z轴加速度 (2字节)
    uint8_t motion_status;   // 运动状态 (1字节)
    uint8_t battery_level;   // 电池电量 (1字节)
    uint16_t checksum;       // 数据校验 (2字节)
} __attribute__((packed));
```

### 控制命令

| 命令 | 值 | 描述 |
|------|----|----- |
| READ_CONFIG | 0x01 | 读取配置 |
| WRITE_CONFIG | 0x02 | 写入配置 |
| RESET_CONFIG | 0x03 | 重置配置 |
| GET_STATUS | 0x04 | 获取状态 |
| START_STREAM | 0x05 | 开始数据流 |
| STOP_STREAM | 0x06 | 停止数据流 |

## 使用示例

### 基本连接和数据接收

```python
import asyncio
from ESP32S3_BLE_Client import ESP32S3BLEClient

async def simple_test():
    client = ESP32S3BLEClient()
    
    # 扫描并连接
    if await client.scan_device():
        if await client.connect():
            # 开始接收IMU数据
            await client.start_imu_notifications()
            
            # 接收10秒数据
            await asyncio.sleep(10)
            
            # 断开连接
            await client.disconnect()

asyncio.run(simple_test())
```

### 读取设备状态

```python
async def read_device_info():
    client = ESP32S3BLEClient()
    
    if await client.scan_device() and await client.connect():
        # 读取状态
        status = await client.read_status()
        print(f"设备状态: {status}")
        
        # 读取配置
        config = await client.read_config()
        print(f"设备配置: {config}")
        
        await client.disconnect()

asyncio.run(read_device_info())
```

## 故障排除

### 1. 找不到设备
- 确保ESP32S3正在运行且处于ACTIVE状态
- 检查ESP32S3的BLE广播是否已启动
- 确保设备在蓝牙范围内（通常<10米）
- 尝试重启ESP32S3设备

### 2. 连接失败
- 检查其他设备是否已连接到ESP32S3
- 尝试重启蓝牙适配器
- 检查防火墙设置
- 确保Python有蓝牙访问权限

### 3. 数据接收异常
- 检查特征UUID是否正确
- 验证数据包格式是否匹配
- 检查ESP32S3端的数据发送逻辑

### 4. Windows特定问题
- 确保Windows蓝牙服务正在运行
- 可能需要管理员权限运行Python脚本
- 检查Windows蓝牙驱动是否最新

## 开发说明

### 添加新功能
1. 在`ESP32S3_BLE_Client.py`中添加新的方法
2. 确保与ESP32S3端的协议保持一致
3. 添加适当的错误处理
4. 更新交互式菜单

### 调试技巧
- 使用`print(data.hex())`查看原始数据
- 启用bleak的调试日志：`logging.getLogger("bleak").setLevel(logging.DEBUG)`
- 使用蓝牙抓包工具分析通信过程

## 许可证

本项目采用MIT许可证。