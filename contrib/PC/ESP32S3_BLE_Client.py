#!/usr/bin/env python3
"""
ESP32S3智能IMU传感器BLE客户端
与ESP32S3建立BLE连接，接收IMU数据并发送控制命令
"""

import asyncio
import struct
import time
import json
from typing import Optional, Dict, Any
from bleak import BleakScanner, BleakClient
from bleak.backends.device import BLEDevice
from bleak.backends.scanner import AdvertisementData

# ESP32S3端对应的UUID定义
DEVICE_NAME = "ESP32S3_IMU_SENSOR"
SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
IMU_DATA_CHAR_UUID = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"    # IMU数据通知
CONFIG_CHAR_UUID = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"      # 配置读写
STATUS_CHAR_UUID = "6E400004-B5A3-F393-E0A9-E50E24DCCA9E"      # 状态信息
CONTROL_CHAR_UUID = "6E400005-B5A3-F393-E0A9-E50E24DCCA9E"     # 控制命令

# BLE命令类型（与ESP32S3端对应）
BLE_CMD_READ_CONFIG = 0x01
BLE_CMD_WRITE_CONFIG = 0x02
BLE_CMD_RESET_CONFIG = 0x03
BLE_CMD_GET_STATUS = 0x04
BLE_CMD_START_STREAM = 0x05
BLE_CMD_STOP_STREAM = 0x06

class IMUDataPacket:
    """IMU数据包结构（与ESP32S3端对应）"""
    def __init__(self, data: bytes):
        if len(data) < 12:  # 最小数据包大小
            raise ValueError(f"数据包太小: {len(data)} bytes")
        
        # 解包数据（小端序）
        unpacked = struct.unpack('<I3hBBH', data[:12])
        self.timestamp = unpacked[0]
        self.accel_x = unpacked[1]
        self.accel_y = unpacked[2] 
        self.accel_z = unpacked[3]
        self.motion_status = unpacked[4]
        self.battery_level = unpacked[5]
        self.checksum = unpacked[6]
        
    def __str__(self):
        return (f"IMU[时间:{self.timestamp}, "
                f"加速度:({self.accel_x},{self.accel_y},{self.accel_z}), "
                f"运动:{self.motion_status}, 电量:{self.battery_level}%]")

class ESP32S3BLEClient:
    """ESP32S3 BLE客户端"""
    
    def __init__(self):
        self.client: Optional[BleakClient] = None
        self.device: Optional[BLEDevice] = None
        self.is_streaming = False
        self.imu_data_count = 0
        self.last_imu_time = 0
        
    async def scan_device(self, timeout: float = 10.0) -> bool:
        """扫描ESP32S3设备"""
        print(f"🔍 扫描设备 '{DEVICE_NAME}'...")
        
        def detection_callback(device: BLEDevice, advertisement_data: AdvertisementData):
            if device.name and DEVICE_NAME in device.name:
                print(f"✅ 发现设备: {device.name} [{device.address}]")
                print(f"   信号强度: {advertisement_data.rssi} dBm")
                if advertisement_data.service_uuids:
                    print(f"   服务UUID: {advertisement_data.service_uuids}")
                return True
            return False
        
        self.device = await BleakScanner.find_device_by_filter(
            detection_callback, timeout=timeout
        )
        
        if not self.device:
            print(f"❌ 未找到设备 '{DEVICE_NAME}'")
            print("   请确保ESP32S3正在广播且处于ACTIVE状态")
            return False
            
        return True
    
    async def connect(self, max_retries: int = 3, timeout: float = 30.0) -> bool:
        """连接到ESP32S3设备"""
        if not self.device:
            print("❌ 设备未找到，请先扫描")
            return False
            
        for attempt in range(1, max_retries + 1):
            try:
                print(f"🔗 连接尝试 {attempt}/{max_retries}...")
                self.client = BleakClient(self.device.address, timeout=timeout)
                await self.client.connect()
                
                if self.client.is_connected:
                    print(f"✅ 连接成功: {self.device.name}")
                    await self.discover_services()
                    return True
                    
            except Exception as e:
                print(f"❌ 连接失败 (尝试 {attempt}): {e}")
                if attempt < max_retries:
                    await asyncio.sleep(2.0)
                    
        return False
    
    async def discover_services(self):
        """发现并验证服务和特征"""
        if not self.client or not self.client.is_connected:
            return
            
        print("🔍 发现服务和特征...")
        services = self.client.services
        
        target_service = None
        for service in services:
            print(f"   服务: {service.uuid}")
            if service.uuid.upper() == SERVICE_UUID.upper():
                target_service = service
                print(f"   ✅ 找到目标服务: {SERVICE_UUID}")
                
            for char in service.characteristics:
                props = ", ".join(char.properties)
                print(f"     └ 特征: {char.uuid} ({props})")
                
        if not target_service:
            print(f"⚠️  未找到目标服务: {SERVICE_UUID}")
    
    async def imu_data_handler(self, sender: int, data: bytearray):
        """处理IMU数据通知"""
        try:
            imu_packet = IMUDataPacket(bytes(data))
            self.imu_data_count += 1
            current_time = time.time()
            
            # 计算数据频率
            if self.last_imu_time > 0:
                interval = current_time - self.last_imu_time
                frequency = 1.0 / interval if interval > 0 else 0
                print(f"📊 [{self.imu_data_count:04d}] {imu_packet} (频率: {frequency:.1f}Hz)")
            else:
                print(f"📊 [{self.imu_data_count:04d}] {imu_packet}")
                
            self.last_imu_time = current_time
            
        except Exception as e:
            print(f"❌ IMU数据解析错误: {e}")
            print(f"   原始数据: {data.hex()}")
    
    async def start_imu_notifications(self) -> bool:
        """启动IMU数据通知"""
        if not self.client or not self.client.is_connected:
            print("❌ 设备未连接")
            return False
            
        try:
            await self.client.start_notify(IMU_DATA_CHAR_UUID, self.imu_data_handler)
            print("✅ IMU数据通知已启动")
            self.is_streaming = True
            return True
        except Exception as e:
            print(f"❌ 启动IMU通知失败: {e}")
            return False
    
    async def stop_imu_notifications(self) -> bool:
        """停止IMU数据通知"""
        if not self.client or not self.client.is_connected:
            return False
            
        try:
            await self.client.stop_notify(IMU_DATA_CHAR_UUID)
            print("⏹️  IMU数据通知已停止")
            self.is_streaming = False
            return True
        except Exception as e:
            print(f"❌ 停止IMU通知失败: {e}")
            return False
    
    async def send_command(self, command: int, data: bytes = b'') -> bool:
        """发送控制命令"""
        if not self.client or not self.client.is_connected:
            print("❌ 设备未连接")
            return False
            
        try:
            # 构造命令包：[命令字节] + [数据长度] + [数据]
            cmd_packet = struct.pack('<BB', command, len(data)) + data
            await self.client.write_gatt_char(CONTROL_CHAR_UUID, cmd_packet, response=True)
            print(f"✅ 命令已发送: 0x{command:02X}")
            return True
        except Exception as e:
            print(f"❌ 发送命令失败: {e}")
            return False
    
    async def read_status(self) -> Optional[Dict[str, Any]]:
        """读取设备状态"""
        if not self.client or not self.client.is_connected:
            print("❌ 设备未连接")
            return None
            
        try:
            data = await self.client.read_gatt_char(STATUS_CHAR_UUID)
            if len(data) >= 8:
                # 解析状态数据（根据ESP32S3端的实现调整）
                unpacked = struct.unpack('<BBHHHH', data[:8])
                status = {
                    'current_state': unpacked[0],
                    'battery_level': unpacked[1],
                    'uptime_seconds': unpacked[2],
                    'motion_count': unpacked[3],
                    'ble_connect_count': unpacked[4],
                    'deep_sleep_count': unpacked[5]
                }
                print(f"📋 设备状态: {status}")
                return status
            else:
                print(f"⚠️  状态数据长度不足: {len(data)} bytes")
                return None
        except Exception as e:
            print(f"❌ 读取状态失败: {e}")
            return None
    
    async def read_config(self) -> Optional[Dict[str, Any]]:
        """读取设备配置"""
        if not self.client or not self.client.is_connected:
            print("❌ 设备未连接")
            return None
            
        try:
            data = await self.client.read_gatt_char(CONFIG_CHAR_UUID)
            if len(data) >= 16:
                # 解析配置数据（根据ESP32S3端的system_config结构调整）
                unpacked = struct.unpack('<BBBII4I', data[:24])
                config = {
                    'deep_sleep_threshold': unpacked[0],
                    'active_threshold': unpacked[1],
                    'motion_duration': unpacked[2],
                    'active_timeout': unpacked[3],
                    'reconnect_window': unpacked[4],
                    'advertising_intervals': list(unpacked[5:9])
                }
                print(f"⚙️  设备配置: {json.dumps(config, indent=2)}")
                return config
            else:
                print(f"⚠️  配置数据长度不足: {len(data)} bytes")
                return None
        except Exception as e:
            print(f"❌ 读取配置失败: {e}")
            return None
    
    async def disconnect(self):
        """断开连接"""
        if self.client and self.client.is_connected:
            try:
                if self.is_streaming:
                    await self.stop_imu_notifications()
                await self.client.disconnect()
                print("🔌 连接已断开")
            except Exception as e:
                print(f"❌ 断开连接时出错: {e}")
        self.client = None
        self.device = None

class InteractiveController:
    """交互式控制器"""
    
    def __init__(self, ble_client: ESP32S3BLEClient):
        self.ble_client = ble_client
        
    async def show_menu(self):
        """显示菜单"""
        print("\n" + "="*50)
        print("ESP32S3 IMU传感器 BLE控制台")
        print("="*50)
        print("1. 开始IMU数据流")
        print("2. 停止IMU数据流") 
        print("3. 读取设备状态")
        print("4. 读取设备配置")
        print("5. 发送开始流命令")
        print("6. 发送停止流命令")
        print("7. 重置配置")
        print("8. 显示连接信息")
        print("0. 退出")
        print("-"*50)
    
    async def run(self):
        """运行交互式控制"""
        loop = asyncio.get_event_loop()
        
        while True:
            await self.show_menu()
            try:
                choice = await loop.run_in_executor(None, input, "请选择操作 (0-8): ")
                choice = choice.strip()
                
                if choice == '0':
                    print("👋 退出程序")
                    break
                elif choice == '1':
                    await self.ble_client.start_imu_notifications()
                elif choice == '2':
                    await self.ble_client.stop_imu_notifications()
                elif choice == '3':
                    await self.ble_client.read_status()
                elif choice == '4':
                    await self.ble_client.read_config()
                elif choice == '5':
                    await self.ble_client.send_command(BLE_CMD_START_STREAM)
                elif choice == '6':
                    await self.ble_client.send_command(BLE_CMD_STOP_STREAM)
                elif choice == '7':
                    await self.ble_client.send_command(BLE_CMD_RESET_CONFIG)
                elif choice == '8':
                    await self.show_connection_info()
                else:
                    print("❌ 无效选择")
                    
            except KeyboardInterrupt:
                print("\n👋 用户中断，退出程序")
                break
            except Exception as e:
                print(f"❌ 操作错误: {e}")
    
    async def show_connection_info(self):
        """显示连接信息"""
        if self.ble_client.client and self.ble_client.client.is_connected:
            print(f"🔗 连接状态: 已连接")
            print(f"📱 设备名称: {self.ble_client.device.name}")
            print(f"📍 设备地址: {self.ble_client.device.address}")
            print(f"📊 数据流状态: {'运行中' if self.ble_client.is_streaming else '已停止'}")
            print(f"📈 接收数据包: {self.ble_client.imu_data_count}")
        else:
            print("❌ 设备未连接")

async def main():
    """主函数"""
    print("🚀 ESP32S3智能IMU传感器BLE客户端启动")
    
    ble_client = ESP32S3BLEClient()
    
    try:
        # 1. 扫描设备
        if not await ble_client.scan_device():
            return
        
        # 2. 连接设备
        if not await ble_client.connect():
            return
        
        # 3. 启动交互式控制
        controller = InteractiveController(ble_client)
        await controller.run()
        
    except KeyboardInterrupt:
        print("\n👋 用户中断")
    except Exception as e:
        print(f"❌ 程序错误: {e}")
    finally:
        # 4. 清理资源
        await ble_client.disconnect()
        print("🏁 程序结束")

if __name__ == "__main__":
    # 检查依赖
    try:
        import bleak
        # 尝试获取版本信息，如果失败则显示已安装
        try:
            version = bleak.__version__
            print(f"✅ Bleak版本: {version}")
        except AttributeError:
            # 某些版本的bleak没有__version__属性
            print("✅ Bleak库已安装")
    except ImportError:
        print("❌ 请安装bleak库: pip install bleak")
        exit(1)
    
    # 运行主程序
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\n👋 程序被用户中断")