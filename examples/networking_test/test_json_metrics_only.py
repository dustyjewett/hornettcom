#!/usr/bin/env python3
"""
Simple test to check if JSON_METRICS are being output by ESP32 devices
"""

import serial
import serial.tools.list_ports
import time
import json

def test_json_metrics():
    """Test if JSON_METRICS are being output"""
    print("🔍 Looking for ESP32 devices...")

    # Find first ESP32 device
    ports = serial.tools.list_ports.comports()
    esp32_port = None

    for port in ports:
        if 'usbmodem' in port.device:
            esp32_port = port.device
            break

    if not esp32_port:
        print("❌ No ESP32 devices found")
        return

    print(f"📡 Connecting to {esp32_port}...")

    try:
        ser = serial.Serial(esp32_port, 115200, timeout=1)
        print("✅ Connected! Listening for JSON_METRICS...")
        print("=" * 60)

        json_metrics_count = 0
        json_audio_count = 0
        json_status_count = 0

        start_time = time.time()
        while time.time() - start_time < 60:  # Listen for 60 seconds
            if ser.in_waiting > 0:
                line = ser.readline().decode('utf-8', errors='ignore').strip()
                if line:
                    # Count different JSON types
                    if 'JSON_METRICS:' in line:
                        json_metrics_count += 1
                        print(f"🎯 JSON_METRICS #{json_metrics_count}: {line}")

                        # Try to parse the JSON part
                        try:
                            json_start = line.find('JSON_METRICS:') + len('JSON_METRICS:')
                            json_str = line[json_start:].strip()
                            json_data = json.loads(json_str)
                            print(f"   ✅ Parsed: frames_sent={json_data.get('frames_sent')}, frames_received={json_data.get('frames_received')}, heap={json_data.get('heap_free_bytes')}")
                        except Exception as e:
                            print(f"   ❌ Parse error: {e}")
                        print()

                    elif 'JSON_AUDIO:' in line:
                        json_audio_count += 1
                        if json_audio_count % 50 == 0:  # Log every 50th
                            print(f"📞 JSON_AUDIO count: {json_audio_count}")

                    elif 'JSON_STATUS:' in line:
                        json_status_count += 1
                        if json_status_count % 50 == 0:  # Log every 50th
                            print(f"📝 JSON_STATUS count: {json_status_count}")

        ser.close()
        print(f"\n📊 Final counts:")
        print(f"   JSON_METRICS: {json_metrics_count}")
        print(f"   JSON_AUDIO: {json_audio_count}")
        print(f"   JSON_STATUS: {json_status_count}")

        if json_metrics_count == 0:
            print("\n❌ No JSON_METRICS detected - this explains the zero performance data!")
        else:
            print(f"\n✅ JSON_METRICS are working - should be getting ~{json_metrics_count} per 2 minutes")

    except Exception as e:
        print(f"❌ Error: {e}")

if __name__ == "__main__":
    test_json_metrics()