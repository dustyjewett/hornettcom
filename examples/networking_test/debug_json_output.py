#!/usr/bin/env python3
"""
Debug JSON output from ESP32 devices
Shows raw serial output to identify JSON formatting issues
"""

import serial
import serial.tools.list_ports
import time
import asyncio

async def debug_json_output():
    """Debug JSON output from ESP32 devices"""
    print("🔍 Looking for ESP32 devices...")

    # Find ESP32-like devices
    ports = serial.tools.list_ports.comports()
    esp32_ports = []

    for port in ports:
        if any(vid_pid in port.hwid for vid_pid in ['10C4:EA60', '1A86:7523', '0403:6001']) or \
           'usbmodem' in port.device or 'ttyUSB' in port.device:
            esp32_ports.append(port.device)
            print(f"   Found: {port.device} ({port.description})")

    if not esp32_ports:
        print("❌ No ESP32 devices found")
        return

    # Connect to first device
    port = esp32_ports[0]
    print(f"\n📡 Connecting to {port}...")

    try:
        ser = serial.Serial(port, 115200, timeout=1)
        print("✅ Connected! Listening for JSON output...")
        print("=" * 60)

        start_time = time.time()
        while time.time() - start_time < 20:  # Listen for 20 seconds
            if ser.in_waiting > 0:
                line = ser.readline().decode('utf-8', errors='ignore').strip()
                if line:
                    # Check for JSON prefixes
                    if 'JSON_METRICS:' in line or 'JSON_AUDIO:' in line or 'JSON_STATUS:' in line:
                        print(f"🔍 RAW JSON LINE: {repr(line)}")

                        # Try to extract JSON part
                        for prefix in ['JSON_METRICS:', 'JSON_AUDIO:', 'JSON_STATUS:']:
                            if prefix in line:
                                json_start = line.find(prefix) + len(prefix)
                                json_part = line[json_start:].strip()
                                print(f"   PREFIX: {prefix}")
                                print(f"   JSON PART: {repr(json_part)}")
                                print(f"   FIRST CHARS: {[ord(c) for c in json_part[:10]]}")
                                break
                        print("-" * 40)
                    else:
                        # Show regular logs - especially debug messages
                        if 'STATUS_MONITOR' in line:
                            print(f"🔍 STATUS_DEBUG: {line}")
                        elif 'METRICS_JSON' in line and 'JSON_' not in line:
                            print(f"🔍 METRICS_DEBUG: {line}")
                        elif len(line) < 200:  # Show shorter lines
                            print(f"📝 {line}")
            else:
                await asyncio.sleep(0.1)

        ser.close()
        print("🏁 Debugging complete")

    except Exception as e:
        print(f"❌ Error: {e}")

if __name__ == "__main__":
    asyncio.run(debug_json_output())