#!/usr/bin/env python3
"""
ESP32S3 BLE连接诊断程序
帮助排查PC端无法找到ESP32S3设备的问题
"""

import asyncio
import time
from typing import List, Dict, Any
from bleak import BleakScanner
from bleak.backends.device import BLEDevice
from bleak.backends.scanner import AdvertisementData

# ESP32S3设备信息
TARGET_DEVICE_NAME = "ESP32S3_IMU_SENSOR"
TARGET_SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"

class BLEConnectionDiagnosis:
    """BLE连接诊断类"""
    
    def __init__(self):
        self.scan_results: List[Dict] = []
        self.target_device_found = False
        
    async def comprehensive_scan(self, duration: int = 30) -> Dict[str, Any]:
        """全面扫描所有BLE设备"""
        print(f"🔍 开始全面BLE设备扫描 ({duration}秒)...")
        print("=" * 60)
        
        all_devices = {}
        target_devices = []
        scan_count = 0
        
        start_time = time.time()
        end_time = start_time + duration
        
        while time.time() < end_time:
            scan_count += 1
            remaining_time = int(end_time - time.time())
            print(f"\r扫描进度: {scan_count:03d} | 剩余时间: {remaining_time:02d}秒", end="", flush=True)
            
            try:
                # 扫描设备
                devices = await BleakScanner.discover(timeout=2.0)
                
                for device in devices:
                    device_key = device.address
                    device_info = {
                        'name': device.name or "未知设备",
                        'address': device.address,
                        'rssi': getattr(device, 'rssi', 'N/A'),
                        'last_seen': time.time()
                    }
                    
                    # 更新设备信息
                    all_devices[device_key] = device_info
                    
                    # 检查是否是目标设备
                    if device.name and TARGET_DEVICE_NAME in device.name:
                        target_devices.append(device_info)
                        self.target_device_found = True
                        print(f"\n✅ 找到目标设备: {device.name} [{device.address}] RSSI: {device_info['rssi']}")
                        
            except Exception as e:
                print(f"\n⚠️  扫描错误: {e}")
            
            await asyncio.sleep(1)
        
        print(f"\n\n📊 扫描结果统计:")
        print(f"   总扫描次数: {scan_count}")
        print(f"   发现设备总数: {len(all_devices)}")
        print(f"   目标设备发现次数: {len(target_devices)}")
        
        return {
            'total_devices': len(all_devices),
            'target_devices': target_devices,
            'all_devices': list(all_devices.values()),
            'scan_count': scan_count
        }
    
    async def analyze_nearby_devices(self) -> None:
        """分析附近的BLE设备"""
        print("\n🔍 分析附近BLE设备...")
        print("-" * 40)
        
        try:
            devices = await BleakScanner.discover(timeout=10.0)
            
            if not devices:
                print("❌ 未发现任何BLE设备")
                print("\n可能原因:")
                print("  1. 蓝牙适配器未启用")
                print("  2. 蓝牙驱动问题")
                print("  3. 权限不足")
                return
            
            print(f"📱 发现 {len(devices)} 个BLE设备:")
            
            esp32_devices = []
            similar_devices = []
            
            for i, device in enumerate(devices, 1):
                name = device.name or "未知设备"
                address = device.address
                rssi = getattr(device, 'rssi', 'N/A')
                
                print(f"  {i:2d}. {name:<25} [{address}] RSSI: {rssi}")
                
                # 检查ESP32相关设备
                if any(keyword in name.upper() for keyword in ['ESP32', 'ESP', 'ESPRESSIF']):
                    esp32_devices.append((name, address, rssi))
                
                # 检查相似名称设备
                if any(keyword in name.upper() for keyword in ['IMU', 'SENSOR', 'SMART']):
                    similar_devices.append((name, address, rssi))
            
            # 分析ESP32设备
            if esp32_devices:
                print(f"\n🎯 发现 {len(esp32_devices)} 个ESP32相关设备:")
                for name, addr, rssi in esp32_devices:
                    print(f"     {name} [{addr}] RSSI: {rssi}")
            
            # 分析相似设备
            if similar_devices:
                print(f"\n🔍 发现 {len(similar_devices)} 个可能相关的设备:")
                for name, addr, rssi in similar_devices:
                    print(f"     {name} [{addr}] RSSI: {rssi}")
                    
        except Exception as e:
            print(f"❌ 设备分析失败: {e}")
    
    async def check_target_device_specifically(self) -> bool:
        """专门检查目标设备"""
        print(f"\n🎯 专门搜索目标设备: {TARGET_DEVICE_NAME}")
        print("-" * 50)
        
        found_count = 0
        
        for attempt in range(10):
            print(f"尝试 {attempt + 1}/10...", end=" ")
            
            try:
                device = await BleakScanner.find_device_by_filter(
                    lambda d, ad: d.name and TARGET_DEVICE_NAME in d.name,
                    timeout=3.0
                )
                
                if device:
                    found_count += 1
                    rssi = getattr(device, 'rssi', 'N/A')
                    print(f"✅ 找到! RSSI: {rssi}")
                else:
                    print("❌ 未找到")
                    
            except Exception as e:
                print(f"⚠️  错误: {e}")
            
            await asyncio.sleep(1)
        
        success_rate = (found_count / 10) * 100
        print(f"\n📊 目标设备检测结果:")
        print(f"   成功检测次数: {found_count}/10")
        print(f"   检测成功率: {success_rate:.1f}%")
        
        return found_count > 0
    
    async def bluetooth_adapter_check(self) -> Dict[str, Any]:
        """检查蓝牙适配器状态"""
        print("\n🔧 检查蓝牙适配器状态...")
        print("-" * 30)
        
        adapter_info = {
            'bleak_available': False,
            'scan_capability': False,
            'error_messages': []
        }
        
        try:
            # 检查bleak库
            import bleak
            adapter_info['bleak_available'] = True
            print("✅ Bleak库可用")
            
            # 测试扫描能力
            devices = await BleakScanner.discover(timeout=2.0)
            adapter_info['scan_capability'] = True
            print(f"✅ 蓝牙扫描功能正常 (发现 {len(devices)} 个设备)")
            
        except ImportError as e:
            adapter_info['error_messages'].append(f"Bleak库导入失败: {e}")
            print(f"❌ Bleak库导入失败: {e}")
            
        except Exception as e:
            adapter_info['error_messages'].append(f"蓝牙扫描失败: {e}")
            print(f"❌ 蓝牙扫描失败: {e}")
        
        return adapter_info
    
    def generate_diagnosis_report(self, scan_results: Dict, adapter_info: Dict) -> None:
        """生成诊断报告"""
        print("\n" + "=" * 60)
        print("📋 BLE连接诊断报告")
        print("=" * 60)
        
        # 目标设备状态
        print(f"\n🎯 目标设备状态:")
        if scan_results['target_devices']:
            print(f"   ✅ 找到目标设备: {len(scan_results['target_devices'])} 次")
            for device in scan_results['target_devices']:
                print(f"      设备: {device['name']} [{device['address']}]")
                print(f"      信号强度: {device['rssi']} dBm")
        else:
            print(f"   ❌ 未找到目标设备: {TARGET_DEVICE_NAME}")
        
        # 蓝牙环境状态
        print(f"\n🔧 蓝牙环境状态:")
        print(f"   Bleak库: {'✅ 可用' if adapter_info['bleak_available'] else '❌ 不可用'}")
        print(f"   扫描功能: {'✅ 正常' if adapter_info['scan_capability'] else '❌ 异常'}")
        print(f"   发现设备总数: {scan_results['total_devices']}")
        
        # 问题诊断
        print(f"\n🔍 问题诊断:")
        
        if not scan_results['target_devices']:
            print("   ❌ 无法找到目标设备，可能原因:")
            print("      1. ESP32S3设备未启动或未进入ACTIVE状态")
            print("      2. BLE广播未启动或已超时停止")
            print("      3. 设备名称不匹配")
            print("      4. 设备距离过远或信号被遮挡")
            print("      5. ESP32S3的BLE初始化失败")
        
        if not adapter_info['scan_capability']:
            print("   ❌ 蓝牙扫描功能异常，可能原因:")
            print("      1. 蓝牙适配器未启用")
            print("      2. 蓝牙驱动问题")
            print("      3. 权限不足")
            print("      4. 系统蓝牙服务未运行")
        
        if adapter_info['error_messages']:
            print("   ⚠️  错误信息:")
            for error in adapter_info['error_messages']:
                print(f"      - {error}")
        
        # 解决建议
        print(f"\n💡 解决建议:")
        
        if not scan_results['target_devices']:
            print("   ESP32S3设备端:")
            print("      1. 检查设备是否正常启动")
            print("      2. 轻微晃动设备触发运动检测进入ACTIVE状态")
            print("      3. 通过串口监控查看BLE初始化和广播状态")
            print("      4. 确认设备名称为 'ESP32S3_IMU_SENSOR'")
            print("      5. 检查BLE广播是否在12秒内超时停止")
        
        print("   PC端:")
        print("      1. 确保蓝牙适配器已启用")
        print("      2. 更新蓝牙驱动程序")
        print("      3. 以管理员权限运行Python脚本")
        print("      4. 重启蓝牙服务")
        print("      5. 减少设备间距离（<5米）")
        print("      6. 关闭其他蓝牙应用程序")
    
    async def run_diagnosis(self):
        """运行完整诊断"""
        print("🚀 ESP32S3 BLE连接诊断程序")
        print("帮助排查PC端无法找到设备的问题")
        print("=" * 60)
        
        # 1. 检查蓝牙适配器
        adapter_info = await self.bluetooth_adapter_check()
        
        # 2. 分析附近设备
        await self.analyze_nearby_devices()
        
        # 3. 专门搜索目标设备
        target_found = await self.check_target_device_specifically()
        
        # 4. 全面扫描
        scan_results = await self.comprehensive_scan(20)
        
        # 5. 生成诊断报告
        self.generate_diagnosis_report(scan_results, adapter_info)

async def main():
    """主函数"""
    diagnosis = BLEConnectionDiagnosis()
    
    try:
        await diagnosis.run_diagnosis()
    except KeyboardInterrupt:
        print("\n👋 诊断被用户中断")
    except Exception as e:
        print(f"\n❌ 诊断过程中出现错误: {e}")

if __name__ == "__main__":
    print("🔧 ESP32S3 BLE连接诊断工具")
    print("解决 '未找到设备 ESP32S3_IMU_SENSOR' 问题")
    print("-" * 60)
    
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\n👋 程序被用户中断")
    except Exception as e:
        print(f"\n❌ 程序错误: {e}")
        print("\n请检查:")
        print("1. 是否安装了bleak库: pip install bleak")
        print("2. Python版本是否支持 (3.7+)")
        print("3. 蓝牙适配器是否正常工作")