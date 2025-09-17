#!/usr/bin/env python3
"""
简单的串口监控脚本
"""
import serial
import time

def monitor_serial(port='COM3', baudrate=115200):
    """监控串口输出"""
    try:
        print(f"连接到串口 {port}，波特率 {baudrate}")
        print("按 Ctrl+C 退出")
        print("-" * 60)
        
        with serial.Serial(port, baudrate, timeout=1) as ser:
            while True:
                if ser.in_waiting > 0:
                    data = ser.readline().decode('utf-8', errors='ignore').strip()
                    if data:
                        print(data)
                time.sleep(0.01)
                
    except KeyboardInterrupt:
        print("\n监控已停止")
    except Exception as e:
        print(f"错误: {e}")
        print("请检查:")
        print("1. ESP32S3是否正确连接到COM3")
        print("2. 串口是否被其他程序占用")
        print("3. 设备驱动是否正常")

if __name__ == "__main__":
    monitor_serial()