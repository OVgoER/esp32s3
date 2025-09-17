#!/usr/bin/env python3
import asyncio
import struct
from bleak import BleakScanner, BleakClient

# 与ESP32S3端对应的UUID（更新为实际项目的UUID）
DEVICE_NAME = "ESP32S3_IMU_SENSOR"
SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
IMU_DATA_CHAR_UUID = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"    # IMU数据通知
CONFIG_CHAR_UUID = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"      # 配置读写
STATUS_CHAR_UUID = "6E400004-B5A3-F393-E0A9-E50E24DCCA9E"      # 状态信息
CONTROL_CHAR_UUID = "6E400005-B5A3-F393-E0A9-E50E24DCCA9E"     # 控制命令

# 为了兼容性，保留旧的变量名
CHAR_UUID_RX_FROM_PC = CONTROL_CHAR_UUID  # PC写入ESP32（控制命令）
CHAR_UUID_TX_TO_PC = IMU_DATA_CHAR_UUID   # ESP32通知给PC（IMU数据）

async def notification_handler(sender: int, data: bytearray):
    """
    接收到 ESP32S3 IMU数据通知时调用
    sender: 特征 handle
    data: 收到的IMU数据包字节
    """
    try:
        if len(data) >= 12:
            # 解析IMU数据包（小端序）
            unpacked = struct.unpack('<I3hBBH', data[:12])
            timestamp = unpacked[0]
            accel_x, accel_y, accel_z = unpacked[1:4]
            motion_status = unpacked[4]
            battery_level = unpacked[5]
            checksum = unpacked[6]
            
            print(f"[IMU数据] 时间:{timestamp} "
                  f"加速度:({accel_x:6d},{accel_y:6d},{accel_z:6d}) "
                  f"运动:{motion_status} 电量:{battery_level}% "
                  f"校验:{checksum:04X}")
        else:
            # 如果数据长度不足，显示原始数据
            print(f"[原始数据] 长度:{len(data)} 内容:{data.hex()}")
    except Exception as e:
        print(f"[解析错误] {e} - 原始数据: {data.hex()}")

async def connect_with_retry(address: str,
                             max_retries: int = 3,
                             timeout: float = 30.0,
                             retry_delay: float = 2.0) -> BleakClient:
    """
    尝试多次连接，返回已连接的 BleakClient
    """
    for attempt in range(1, max_retries + 1):
        try:
            client = BleakClient(address, timeout=timeout)
            await client.connect()
            if client.is_connected:
                return client
        except Exception as e:
            print(f"第 {attempt} 次连接失败：{e}")
            await asyncio.sleep(retry_delay)
    raise TimeoutError(f"{max_retries} 次尝试内无法连接到 {address}")

async def user_input_loop(client: BleakClient):
    """
    从终端读取用户输入，并发送到 ESP32。
    输入 'exit' 或 'quit' 则退出。
    """
    loop = asyncio.get_event_loop()
    print("输入命令并回车发送，输入 'exit' 或 'quit' 退出。")
    while True:
        # 在线程池中调用 blocking input()
        cmd = await loop.run_in_executor(None, input, ">>> ")
        cmd = cmd.strip()
        if not cmd:
            continue
        if cmd.lower() in ("exit", "quit"):
            print("退出输入模式，开始清理。")
            break
        try:
            await client.write_gatt_char(CHAR_UUID_RX_FROM_PC, cmd.encode(), response=True)
            print(f"→ 已发送: {cmd}")
        except Exception as e:
            print(f"发送失败：{e}")

async def run():
    # 1. 扫描设备
    print("Scanning for BLE devices...")
    device = await BleakScanner.find_device_by_filter(
        lambda d, ad: d.name and DEVICE_NAME in d.name,
        timeout=10.0
    )
    if not device:
        print(f"未找到名为 '{DEVICE_NAME}' 的设备，请确保 ESP32S3 正在广播。")
        return

    print(f"找到设备 {device.name} [{device.address}], 准备连接…")

    # 2. 连接（含重试）
    client = await connect_with_retry(device.address)
    try:
        print("✅ 已连接")

        # 3. 打印服务 & 特征，确认 UUID 匹配
        try:
            services = await client.get_services()  # 旧版 Bleak
        except AttributeError:
            services = client.services             # 新版 Bleak

        print("发现的服务：")
        for svc in services:
            print(f"  Service {svc.uuid}")
            for char in svc.characteristics:
                props = ",".join(char.properties)
                print(f"    └ Characteristic {char.uuid} (properties: {props})")

        # 4. 启用通知
        await client.start_notify(CHAR_UUID_TX_TO_PC, notification_handler)
        print("✅ 通知已启用，等待 ESP32 通知…")

        # 5. 用户手动输入发送命令
        await user_input_loop(client)

    except Exception as e:
        print("运行时错误：", e)
    finally:
        # 6. 清理：停用通知并断开
        if client.is_connected:
            try:
                await client.stop_notify(CHAR_UUID_TX_TO_PC)
            except Exception:
                pass
            await client.disconnect()
        print("已断开连接，程序结束。")

if __name__ == "__main__":
    try:
        asyncio.run(run())
    except KeyboardInterrupt:
        print("\n用户中断，程序退出。")
