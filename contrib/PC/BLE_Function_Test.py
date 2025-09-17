#!/usr/bin/env python3
"""
ESP32S3 BLE功能综合检测程序
检测系统在不同状态下的BLE广播行为
"""

import asyncio
import struct
import time
from typing import Dict, List, Optional
from bleak import BleakScanner, BleakClient
from bleak.backends.device import BLEDevice
from bleak.backends.scanner import AdvertisementData

# ESP32S3设备信息
DEVICE_NAME = "ESP32S3_IMU_SENSOR"
SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
IMU_DATA_CHAR_UUID = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
STATUS_CHAR_UUID = "6E400004-B5A3-F393-E0A9-E50E24DCCA9E"

class BLEFunctionTest:
    """BLE功能测试类"""
    
    def __init__(self):
        self.scan_results: List[Dict] = []
        self.connection_attempts = 0
        self.successful_connections = 0
        self.data_packets_received = 0
        self.test_start_time = time.time()
        
    async def continuous_scan_test(self, duration: int = 60) -> Dict:
        """持续扫描测试 - 检测设备广播的连续性"""
        print(f"🔍 开始持续扫描测试 ({duration}秒)...")
        
        scan_count = 0
        device_found_count = 0
        rssi_values = []
        
        end_time = time.time() + duration
        
        while time.time() < end_time:
            scan_count += 1
            print(f"扫描 #{scan_count:03d} - 剩余时间: {int(end_time - time.time())}秒", end="")
            
            try:
                device = await BleakScanner.find_device_by_filter(
                    lambda d, ad: d.name and DEVICE_NAME in d.name,
                    timeout=3.0
                )
                
                if device:
                    device_found_count += 1
                    # 获取RSSI值
                    scanner = BleakScanner()
                    devices = await scanner.discover(timeout=1.0)
                    for d in devices:
                        if d.address == device.address:
                            rssi_values.append(getattr(d, 'rssi', -100))
                            break
                    
                    print(f" ✅ 找到设备 (RSSI: {rssi_values[-1] if rssi_values else 'N/A'})")
                else:
                    print(" ❌ 未找到设备")
                    
            except Exception as e:
                print(f" ⚠️  扫描错误: {e}")
            
            await asyncio.sleep(2)  # 每2秒扫描一次
        
        # 计算统计信息
        detection_rate = (device_found_count / scan_count) * 100 if scan_count > 0 else 0
        avg_rssi = sum(rssi_values) / len(rssi_values) if rssi_values else 0
        
        result = {
            'total_scans': scan_count,
            'device_found': device_found_count,
            'detection_rate': detection_rate,
            'avg_rssi': avg_rssi,
            'rssi_range': (min(rssi_values), max(rssi_values)) if rssi_values else (0, 0)
        }
        
        print(f"\n📊 扫描测试结果:")
        print(f"   总扫描次数: {result['total_scans']}")
        print(f"   发现设备次数: {result['device_found']}")
        print(f"   检测成功率: {result['detection_rate']:.1f}%")
        print(f"   平均信号强度: {result['avg_rssi']:.1f} dBm")
        
        return result
    
    async def advertising_pattern_analysis(self) -> Dict:
        """广播模式分析 - 分析广播间隔变化"""
        print("📡 开始广播模式分析...")
        
        detection_times = []
        intervals = []
        
        # 连续检测15秒，记录发现设备的时间点
        end_time = time.time() + 15
        last_detection_time = None
        
        while time.time() < end_time:
            try:
                device = await BleakScanner.find_device_by_filter(
                    lambda d, ad: d.name and DEVICE_NAME in d.name,
                    timeout=0.5
                )
                
                if device:
                    current_time = time.time()
                    detection_times.append(current_time)
                    
                    if last_detection_time:
                        interval = current_time - last_detection_time
                        intervals.append(interval)
                        print(f"⏱️  检测间隔: {interval:.2f}秒")
                    
                    last_detection_time = current_time
                    
            except Exception:
                pass
            
            await asyncio.sleep(0.1)
        
        # 分析广播模式
        if intervals:
            avg_interval = sum(intervals) / len(intervals)
            min_interval = min(intervals)
            max_interval = max(intervals)
            
            # 根据ESP32S3的广播调度判断阶段
            phase_analysis = self._analyze_advertising_phases(intervals)
        else:
            avg_interval = min_interval = max_interval = 0
            phase_analysis = "无法分析"
        
        result = {
            'detection_count': len(detection_times),
            'avg_interval': avg_interval,
            'min_interval': min_interval,
            'max_interval': max_interval,
            'phase_analysis': phase_analysis
        }
        
        print(f"\n📊 广播模式分析结果:")
        print(f"   检测次数: {result['detection_count']}")
        print(f"   平均间隔: {result['avg_interval']:.2f}秒")
        print(f"   间隔范围: {result['min_interval']:.2f} - {result['max_interval']:.2f}秒")
        print(f"   阶段分析: {result['phase_analysis']}")
        
        return result
    
    def _analyze_advertising_phases(self, intervals: List[float]) -> str:
        """分析广播阶段"""
        # ESP32S3广播调度: 100ms->200ms->500ms->1000ms
        # 对应的检测间隔大约是: 0.1s->0.2s->0.5s->1.0s
        
        short_intervals = [i for i in intervals if i < 0.3]  # <300ms
        medium_intervals = [i for i in intervals if 0.3 <= i < 0.7]  # 300-700ms
        long_intervals = [i for i in intervals if i >= 0.7]  # >700ms
        
        analysis = []
        if short_intervals:
            analysis.append(f"快速阶段({len(short_intervals)}次)")
        if medium_intervals:
            analysis.append(f"中速阶段({len(medium_intervals)}次)")
        if long_intervals:
            analysis.append(f"慢速阶段({len(long_intervals)}次)")
        
        return " -> ".join(analysis) if analysis else "未检测到明显阶段"
    
    async def connection_stability_test(self) -> Dict:
        """连接稳定性测试"""
        print("🔗 开始连接稳定性测试...")
        
        connection_results = []
        
        for attempt in range(5):
            print(f"连接尝试 {attempt + 1}/5...")
            
            try:
                # 扫描设备
                device = await BleakScanner.find_device_by_filter(
                    lambda d, ad: d.name and DEVICE_NAME in d.name,
                    timeout=5.0
                )
                
                if not device:
                    connection_results.append({'success': False, 'error': '设备未找到'})
                    continue
                
                # 尝试连接
                start_time = time.time()
                client = BleakClient(device.address, timeout=10.0)
                
                await client.connect()
                connect_time = time.time() - start_time
                
                if client.is_connected:
                    # 测试服务发现
                    services = client.services
                    target_service_found = any(
                        s.uuid.upper() == SERVICE_UUID.upper() for s in services
                    )
                    
                    # 保持连接5秒
                    await asyncio.sleep(5)
                    
                    await client.disconnect()
                    
                    connection_results.append({
                        'success': True,
                        'connect_time': connect_time,
                        'service_found': target_service_found
                    })
                    
                    print(f"   ✅ 连接成功 (耗时: {connect_time:.2f}秒)")
                else:
                    connection_results.append({'success': False, 'error': '连接失败'})
                    
            except Exception as e:
                connection_results.append({'success': False, 'error': str(e)})
                print(f"   ❌ 连接失败: {e}")
            
            await asyncio.sleep(2)  # 连接间隔
        
        # 统计结果
        successful = [r for r in connection_results if r['success']]
        success_rate = len(successful) / len(connection_results) * 100
        avg_connect_time = sum(r['connect_time'] for r in successful) / len(successful) if successful else 0
        
        result = {
            'total_attempts': len(connection_results),
            'successful_connections': len(successful),
            'success_rate': success_rate,
            'avg_connect_time': avg_connect_time,
            'results': connection_results
        }
        
        print(f"\n📊 连接稳定性测试结果:")
        print(f"   连接尝试: {result['total_attempts']}")
        print(f"   成功连接: {result['successful_connections']}")
        print(f"   成功率: {result['success_rate']:.1f}%")
        print(f"   平均连接时间: {result['avg_connect_time']:.2f}秒")
        
        return result
    
    async def data_transmission_test(self) -> Dict:
        """数据传输测试"""
        print("📊 开始数据传输测试...")
        
        try:
            # 连接设备
            device = await BleakScanner.find_device_by_filter(
                lambda d, ad: d.name and DEVICE_NAME in d.name,
                timeout=10.0
            )
            
            if not device:
                return {'success': False, 'error': '设备未找到'}
            
            client = BleakClient(device.address)
            await client.connect()
            
            if not client.is_connected:
                return {'success': False, 'error': '连接失败'}
            
            # 数据接收统计
            data_count = 0
            data_errors = 0
            data_rates = []
            last_data_time = time.time()
            
            def data_handler(sender, data):
                nonlocal data_count, data_errors, data_rates, last_data_time
                
                try:
                    current_time = time.time()
                    if data_count > 0:
                        interval = current_time - last_data_time
                        if interval > 0:
                            data_rates.append(1.0 / interval)
                    
                    # 尝试解析IMU数据
                    if len(data) >= 12:
                        unpacked = struct.unpack('<I3hBBH', data[:12])
                        data_count += 1
                        print(f"   📦 数据包 #{data_count}: 时间戳={unpacked[0]}")
                    else:
                        data_errors += 1
                        
                    last_data_time = current_time
                    
                except Exception:
                    data_errors += 1
            
            # 启动数据通知
            await client.start_notify(IMU_DATA_CHAR_UUID, data_handler)
            print("   ✅ 数据通知已启动，接收10秒数据...")
            
            # 接收10秒数据
            await asyncio.sleep(10)
            
            await client.stop_notify(IMU_DATA_CHAR_UUID)
            await client.disconnect()
            
            # 计算统计信息
            avg_rate = sum(data_rates) / len(data_rates) if data_rates else 0
            
            result = {
                'success': True,
                'data_packets': data_count,
                'data_errors': data_errors,
                'avg_data_rate': avg_rate,
                'error_rate': data_errors / (data_count + data_errors) * 100 if (data_count + data_errors) > 0 else 0
            }
            
            print(f"\n📊 数据传输测试结果:")
            print(f"   接收数据包: {result['data_packets']}")
            print(f"   数据错误: {result['data_errors']}")
            print(f"   平均数据率: {result['avg_data_rate']:.1f} Hz")
            print(f"   错误率: {result['error_rate']:.1f}%")
            
            return result
            
        except Exception as e:
            return {'success': False, 'error': str(e)}
    
    async def system_state_detection(self) -> Dict:
        """系统状态检测"""
        print("🔍 开始系统状态检测...")
        
        try:
            # 连接设备并读取状态
            device = await BleakScanner.find_device_by_filter(
                lambda d, ad: d.name and DEVICE_NAME in d.name,
                timeout=10.0
            )
            
            if not device:
                return {'success': False, 'error': '设备未找到'}
            
            client = BleakClient(device.address)
            await client.connect()
            
            if not client.is_connected:
                return {'success': False, 'error': '连接失败'}
            
            # 尝试读取状态信息
            try:
                status_data = await client.read_gatt_char(STATUS_CHAR_UUID)
                if len(status_data) >= 8:
                    unpacked = struct.unpack('<BBHHHH', status_data[:8])
                    system_status = {
                        'current_state': unpacked[0],
                        'battery_level': unpacked[1],
                        'uptime_seconds': unpacked[2],
                        'motion_count': unpacked[3],
                        'ble_connect_count': unpacked[4],
                        'deep_sleep_count': unpacked[5]
                    }
                    
                    state_names = {0: 'DEEP_SLEEP', 1: 'ACTIVE', 2: 'CONNECTED', 3: 'ERROR'}
                    state_name = state_names.get(system_status['current_state'], 'UNKNOWN')
                    
                    print(f"   📋 系统状态: {state_name} ({system_status['current_state']})")
                    print(f"   🔋 电池电量: {system_status['battery_level']}%")
                    print(f"   ⏱️  运行时间: {system_status['uptime_seconds']}秒")
                    print(f"   🏃 运动次数: {system_status['motion_count']}")
                    
                    result = {'success': True, 'status': system_status, 'state_name': state_name}
                else:
                    result = {'success': False, 'error': '状态数据长度不足'}
                    
            except Exception as e:
                result = {'success': False, 'error': f'读取状态失败: {e}'}
            
            await client.disconnect()
            return result
            
        except Exception as e:
            return {'success': False, 'error': str(e)}
    
    async def run_comprehensive_test(self):
        """运行综合测试"""
        print("🚀 ESP32S3 BLE功能综合检测")
        print("=" * 60)
        
        test_results = {}
        
        # 1. 系统状态检测
        print("\n1️⃣  系统状态检测")
        test_results['system_state'] = await self.system_state_detection()
        
        # 2. 持续扫描测试
        print("\n2️⃣  持续扫描测试")
        test_results['continuous_scan'] = await self.continuous_scan_test(30)
        
        # 3. 广播模式分析
        print("\n3️⃣  广播模式分析")
        test_results['advertising_pattern'] = await self.advertising_pattern_analysis()
        
        # 4. 连接稳定性测试
        print("\n4️⃣  连接稳定性测试")
        test_results['connection_stability'] = await self.connection_stability_test()
        
        # 5. 数据传输测试
        print("\n5️⃣  数据传输测试")
        test_results['data_transmission'] = await self.data_transmission_test()
        
        # 生成综合报告
        self.generate_comprehensive_report(test_results)
        
        return test_results
    
    def generate_comprehensive_report(self, results: Dict):
        """生成综合测试报告"""
        print("\n" + "=" * 60)
        print("📋 ESP32S3 BLE功能检测报告")
        print("=" * 60)
        
        # 系统状态分析
        if results['system_state']['success']:
            state_info = results['system_state']
            print(f"\n🔍 系统状态分析:")
            print(f"   当前状态: {state_info['state_name']}")
            print(f"   BLE广播条件: {'✅ 满足' if state_info['state_name'] == 'ACTIVE' else '❌ 不满足'}")
            
            if state_info['state_name'] == 'ACTIVE':
                print("   📡 系统处于ACTIVE状态，应该正在进行BLE广播")
            elif state_info['state_name'] == 'DEEP_SLEEP':
                print("   😴 系统处于DEEP_SLEEP状态，不会进行BLE广播")
            elif state_info['state_name'] == 'CONNECTED':
                print("   🔗 系统处于CONNECTED状态，已停止广播")
        
        # BLE广播性能分析
        scan_result = results['continuous_scan']
        print(f"\n📡 BLE广播性能:")
        print(f"   检测成功率: {scan_result['detection_rate']:.1f}%")
        
        if scan_result['detection_rate'] >= 80:
            print("   ✅ 广播稳定性: 优秀")
        elif scan_result['detection_rate'] >= 60:
            print("   ⚠️  广播稳定性: 良好")
        else:
            print("   ❌ 广播稳定性: 需要改进")
        
        # 连接性能分析
        conn_result = results['connection_stability']
        print(f"\n🔗 连接性能:")
        print(f"   连接成功率: {conn_result['success_rate']:.1f}%")
        print(f"   平均连接时间: {conn_result['avg_connect_time']:.2f}秒")
        
        # 数据传输性能
        if results['data_transmission']['success']:
            data_result = results['data_transmission']
            print(f"\n📊 数据传输性能:")
            print(f"   数据包接收: {data_result['data_packets']} 个")
            print(f"   数据传输率: {data_result['avg_data_rate']:.1f} Hz")
            print(f"   数据错误率: {data_result['error_rate']:.1f}%")
        
        # 总结
        print(f"\n📝 总结:")
        
        # 判断BLE功能是否正常
        ble_functional = (
            scan_result['detection_rate'] > 50 and
            conn_result['success_rate'] > 50
        )
        
        if ble_functional:
            print("   ✅ BLE功能正常运行")
            print("   ✅ 系统能够在ACTIVE状态下正确进行BLE广播")
        else:
            print("   ❌ BLE功能存在问题")
            print("   ❌ 需要检查硬件连接和软件配置")
        
        # 状态转换建议
        if results['system_state']['success']:
            current_state = results['system_state']['state_name']
            if current_state == 'DEEP_SLEEP':
                print("\n💡 建议:")
                print("   - 触发运动检测以进入ACTIVE状态")
                print("   - 检查MPU6050运动传感器是否正常工作")
            elif current_state == 'ACTIVE':
                print("\n💡 当前状态最佳:")
                print("   - 系统正在ACTIVE状态下进行BLE广播")
                print("   - 可以尝试连接并接收IMU数据")

async def main():
    """主函数"""
    test = BLEFunctionTest()
    
    try:
        await test.run_comprehensive_test()
    except KeyboardInterrupt:
        print("\n👋 测试被用户中断")
    except Exception as e:
        print(f"\n❌ 测试过程中出现错误: {e}")

if __name__ == "__main__":
    print("🔧 ESP32S3 BLE功能综合检测程序")
    print("检测系统在不同状态下的BLE广播行为")
    print("-" * 60)
    
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\n👋 程序被用户中断")