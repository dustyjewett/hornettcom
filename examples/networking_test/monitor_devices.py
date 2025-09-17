#!/usr/bin/env python3
"""
ESP32-S3-Zero Mesh Network Monitor
Automatically detects and monitors multiple ESP32-S3-Zero devices running the networking test.
"""

import serial
import threading
import time
import sys
import glob
import re
import signal
import atexit
from datetime import datetime

class DeviceMonitor:
    def __init__(self, port, device_id):
        self.port = port
        self.device_id = device_id
        self.serial_conn = None
        self.running = False
        self.thread = None
        self.mac_address = "Unknown"

    def connect(self):
        try:
            self.serial_conn = serial.Serial(self.port, 115200, timeout=1)
            print(f"✅ Connected to {self.device_id} on {self.port}")
            return True
        except Exception as e:
            print(f"❌ Failed to connect to {self.port}: {e}")
            return False

    def start_monitoring(self):
        if not self.serial_conn:
            return False

        self.running = True
        self.thread = threading.Thread(target=self._monitor_loop, daemon=True)
        self.thread.start()
        return True

    def stop_monitoring(self):
        self.running = False
        if self.thread:
            self.thread.join(timeout=2)
        if self.serial_conn and self.serial_conn.is_open:
            try:
                self.serial_conn.close()
                print(f"🔌 Disconnected from {self.device_id}")
            except Exception as e:
                print(f"⚠️ Warning closing {self.device_id}: {e}")

    def _monitor_loop(self):
        while self.running:
            try:
                if self.serial_conn and self.serial_conn.is_open:
                    if self.serial_conn.in_waiting > 0:
                        line = self.serial_conn.readline().decode('utf-8', errors='ignore').strip()
                        if line:
                            self._process_line(line)
                else:
                    # Serial connection lost
                    print(f"❌ Serial connection lost for {self.device_id}")
                    break
            except (serial.SerialException, OSError) as e:
                print(f"❌ Serial error for {self.device_id}: {e}")
                break
            except Exception as e:
                print(f"❌ Unexpected error reading from {self.device_id}: {e}")
                break
            time.sleep(0.01)

        # Ensure serial port is closed when loop exits
        if self.serial_conn and self.serial_conn.is_open:
            try:
                self.serial_conn.close()
            except:
                pass

    def _process_line(self, line):
        timestamp = datetime.now().strftime("%H:%M:%S.%f")[:-3]

        # Extract MAC address if present
        mac_match = re.search(r'([0-9a-f]{2}:[0-9a-f]{2}:[0-9a-f]{2}:[0-9a-f]{2}:[0-9a-f]{2}:[0-9a-f]{2})', line.lower())
        if mac_match and self.mac_address == "Unknown":
            self.mac_address = mac_match.group(1).upper()
            print(f"📡 {self.device_id} MAC: {self.mac_address}")

        # Color code different types of messages
        if "ERROR" in line or "error" in line or "abort" in line:
            color = "\033[91m"  # Red
        elif "WARN" in line or "warn" in line:
            color = "\033[93m"  # Yellow
        elif "🚀" in line or "✅" in line or "🔗" in line:
            color = "\033[92m"  # Green
        elif "mesh" in line.lower():
            color = "\033[96m"  # Cyan
        elif "wifi" in line.lower():
            color = "\033[94m"  # Blue
        else:
            color = "\033[0m"   # Default

        reset_color = "\033[0m"

        # Format output with device identifier and timestamp
        print(f"{color}[{timestamp}] {self.device_id}: {line}{reset_color}")

def find_esp32_devices():
    """Find all potential ESP32 serial ports"""
    patterns = [
        '/dev/cu.usbmodem*',
        '/dev/tty.usbmodem*',
        '/dev/cu.usbserial*',
        '/dev/tty.usbserial*'
    ]

    devices = []
    for pattern in patterns:
        devices.extend(glob.glob(pattern))

    # Remove duplicates and sort
    unique_devices = sorted(list(set(devices)))

    # Filter for likely ESP32 devices
    esp_devices = []
    for device in unique_devices:
        if 'cu.' in device:  # Prefer cu. devices over tty.
            esp_devices.append(device)

    return esp_devices

# Global monitors list for cleanup
global_monitors = []

def cleanup_monitors():
    """Cleanup function to ensure all serial ports are closed"""
    if global_monitors:
        print("\n🧹 Cleaning up connections...")
        for monitor in global_monitors:
            try:
                monitor.stop_monitoring()
            except Exception as e:
                print(f"⚠️ Error during cleanup: {e}")
        global_monitors.clear()

def signal_handler(signum, frame):
    """Handle SIGINT (Ctrl+C) and SIGTERM signals"""
    print(f"\n🛑 Received signal {signum}, shutting down...")
    cleanup_monitors()
    sys.exit(0)

def main():
    global global_monitors

    # Register signal handlers
    signal.signal(signal.SIGINT, signal_handler)
    signal.signal(signal.SIGTERM, signal_handler)
    # Register cleanup function to run on exit
    atexit.register(cleanup_monitors)

    print("🔍 ESP32-S3-Zero Mesh Network Monitor")
    print("=" * 50)

    # Find devices
    devices = find_esp32_devices()
    if not devices:
        print("❌ No ESP32 devices found. Please connect your ESP32-S3-Zero devices.")
        return

    print(f"📱 Found {len(devices)} potential device(s):")
    for i, device in enumerate(devices):
        print(f"  {i+1}. {device}")

    print("\n🔄 Connecting to devices...")

    # Create monitors for each device
    monitors = []
    for i, port in enumerate(devices):
        device_id = f"ESP32-{i+1}"
        monitor = DeviceMonitor(port, device_id)
        if monitor.connect():
            monitors.append(monitor)

    if not monitors:
        print("❌ Failed to connect to any devices.")
        return

    # Store globally for cleanup
    global_monitors = monitors

    print(f"\n🎯 Monitoring {len(monitors)} device(s). Press Ctrl+C to stop.")
    print("=" * 50)

    # Start monitoring all devices
    for monitor in monitors:
        monitor.start_monitoring()

    try:
        # Keep the main thread alive
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        # This will be caught by signal handler
        pass

if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        print(f"❌ Unexpected error: {e}")
        sys.exit(1)