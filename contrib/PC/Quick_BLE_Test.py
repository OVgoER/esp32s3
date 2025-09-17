#!/usr/bin/env python3
"""
ESP32S3 BLE快速测试脚本
用于快速验证BLE连接和数据接收
"""

import asyncio
import struct
import time
from bleak import BleakScanner, BleakClient

# ESP32S3设备信息
DEVICE_NAME = "ESP32S3_IMU_SENSOR"
SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
IMU_DATA_CHAR_UUID = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"

class QuickBLETest:
    def __init__(self):
        self.client = None
        self.data_count = 0
        self.start_time = time.time()
    
    async def imu_notification_handler(self, sender: int, data: bytearray):
        """处理IMU数据通知"""
        self.data_count += 1
        current_time = time.time()
        elapsed = current_time - self.start_time
        
        try:
            # 解析IMU数据包
            if len(data) >= 12:
                unpacked = struct.unpack('<I3hBBH', data[:12])
                timestamp = unpacked[0]
                accel_x, accel_y, accel_z = unpacked[1:4]
                motion_status = unpacked[4]
                battery_level = unpacked[5]
                
                print(f"[{self.data_count:04d}] 时间:{elapsed:.1f}s "
                      f"加速度:({accel_x:6d},{accel_y:6d},{accel_z:6d}) "
                      f"运动:{motion_status} 电量:{battery_level}%")
            else:
                print(f"[{self.data_count:04d}] 原始数据: {data.hex()}")
                
        except Exception as e:
            print(f"❌ 数据解析错误: {e}")
    
    async def run_test(self):
        """运行快速测试"""
        print("🔍 扫描ESP32S3设备...")
        
        # 扫描设备
        device = await BleakScanner.find_device_by_filter(
            lambda d, ad: d.name and DEVICE_NAME in d.name,
            timeout=10.0
        )
        
        if not device:
            print(f"❌ 未找到设备 '{DEVICE_NAME}'")
            print("请确保ESP32S3正在广播BLE信号")
            return False
        
        print(f"✅ 找到设备: {device.name} [{device.address}]")
        
        # 连接设备
        print("🔗 正在连接...")
        self.client = BleakClient(device.address)
        
        try:
            await self.client.connect()
            print("✅ 连接成功!")
            
            # 显示服务信息
            print("\n📋 设备服务:")
            for service in self.client.services:
                print(f"  服务: {service.uuid}")
                for char in service.characteristics:
                    props = ", ".join(char.properties)
                    print(f"    └ 特征: {char.uuid} ({props})")
            
            # 启动IMU数据通知
            print(f"\n📊 启动IMU数据通知...")
            await self.client.start_notify(IMU_DATA_CHAR_UUID, self.imu_notification_handler)
            print("✅ 通知已启动，开始接收数据...")
            
            # 接收数据30秒
            print("⏱️  接收数据30秒...")
            await asyncio.sleep(30)
            
            # 停止通知
            await self.client.stop_notify(IMU_DATA_CHAR_UUID)
            print(f"\n📈 测试完成! 共接收 {self.data_count} 个数据包")
            
            return True
            
        except Exception as e:
            print(f"❌ 连接或通信错误: {e}")
            return False
        finally:
            if self.client and self.client.is_connected:
                await self.client.disconnect()
                print("🔌 连接已断开")

async def main():
    """主函数"""
    print("🚀 ESP32S3 BLE快速测试")
    print("="*40)
    
    test = QuickBLETest()
    success = await test.run_test()
    
    if success:
        print("\n✅ 测试成功! BLE通信正常")
    else:
        print("\n❌ 测试失败! 请检查:")
        print("  1. ESP32S3是否正在运行")
        print("  2. ESP32S3是否处于ACTIVE状态")
        print("  3. BLE广播是否已启动")
        print("  4. 设备是否在蓝牙范围内")

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\n👋 测试被用户中断")
    except Exception as e:
        print(f"❌ 程序错误: {e}")