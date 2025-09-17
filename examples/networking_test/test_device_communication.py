#!/usr/bin/env python3
"""
Test ESP32 device communication before running load test
"""

import serial
import time
import asyncio
from real_device_interface import RealDeviceInterface

async def test_communication():
    """Test basic communication with ESP32 devices"""
    print("🔍 Testing ESP32 device communication...")

    interface = RealDeviceInterface()

    # Discover devices
    ports = await interface.discover_devices()
    print(f"📱 Found {len(ports)} potential ESP32 devices: {ports}")

    if not ports:
        print("❌ No ESP32 devices found")
        return False

    # Test each device individually
    for port in ports:
        print(f"\n🔌 Testing {port}...")

        try:
            # Open serial connection
            ser = serial.Serial(port, 115200, timeout=2)
            print(f"✅ Connected to {port}")

            # Read some data to see what the device is outputting
            print("📡 Reading device output for 5 seconds...")

            start_time = time.time()
            lines_read = 0

            while time.time() - start_time < 5 and lines_read < 20:
                try:
                    if ser.in_waiting > 0:
                        line = ser.readline().decode('utf-8', errors='ignore').strip()
                        if line:
                            print(f"   📥 {line}")
                            lines_read += 1
                    else:
                        time.sleep(0.1)
                except Exception as e:
                    print(f"   ❌ Read error: {e}")
                    break

            if lines_read == 0:
                print(f"   ⚠️  No data received from {port}")
            else:
                print(f"   ✅ Received {lines_read} lines from {port}")

            ser.close()

        except Exception as e:
            print(f"   ❌ Failed to connect to {port}: {e}")

    return True

async def test_metrics_parsing():
    """Test the metrics collection functionality"""
    print("\n🧪 Testing metrics collection...")

    interface = RealDeviceInterface()

    if await interface.connect_to_devices():
        print("✅ Connected to devices")

        print("📊 Collecting metrics for 10 seconds...")
        for i in range(10):
            metrics = await interface.collect_real_metrics()
            print(f"   Second {i+1}: {len(metrics)} devices reported metrics")

            for device_name, device_metrics in metrics.items():
                print(f"      {device_name}: "
                      f"Frames sent: {device_metrics.get('frames_sent', 0)}, "
                      f"Heap: {device_metrics.get('heap_free_bytes', 0)} bytes, "
                      f"Latency: {device_metrics.get('latency_p95_us', 0)} μs")

            await asyncio.sleep(1)

        interface.disconnect_all()
    else:
        print("❌ Failed to connect to devices")

if __name__ == "__main__":
    print("🧪 ESP32 Device Communication Test")
    print("==================================")

    asyncio.run(test_communication())
    asyncio.run(test_metrics_parsing())