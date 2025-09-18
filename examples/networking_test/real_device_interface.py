#!/usr/bin/env python3
"""
Real Device Interface for 8-Hour Load Test
Connects to ESP32 devices via serial/network for actual metrics collection
"""

import serial
import serial.tools.list_ports
import json
import re
import asyncio
import time
from typing import Dict, List, Optional
from dataclasses import dataclass
import logging
from datetime import datetime

logger = logging.getLogger(__name__)

@dataclass
class DeviceConnection:
    """Represents a connection to an ESP32 device"""
    port: str
    device_name: str
    serial_conn: Optional[serial.Serial]
    last_seen: datetime
    is_connected: bool = False

class RealDeviceInterface:
    """Interface to collect real metrics from ESP32 devices"""

    def __init__(self, baudrate: int = 115200):
        self.baudrate = baudrate
        self.devices: Dict[str, DeviceConnection] = {}
        self.monitoring_active = False

    async def discover_devices(self) -> List[str]:
        """Discover connected ESP32 devices"""
        logger.info("🔍 Discovering ESP32 devices...")

        esp32_ports = []
        ports = serial.tools.list_ports.comports()

        for port in ports:
            # Look for ESP32 devices (common USB-serial chips)
            if any(vid_pid in port.hwid for vid_pid in ['10C4:EA60', '1A86:7523', '0403:6001']):
                esp32_ports.append(port.device)
                logger.info(f"   Found potential ESP32: {port.device} ({port.description})")
            elif 'usbmodem' in port.device or 'ttyUSB' in port.device:
                esp32_ports.append(port.device)
                logger.info(f"   Found ESP32-like device: {port.device}")

        if not esp32_ports:
            logger.warning("⚠️  No ESP32 devices found. Check connections.")
        else:
            logger.info(f"✅ Found {len(esp32_ports)} potential ESP32 devices")

        return esp32_ports

    async def connect_to_devices(self) -> bool:
        """Connect to all discovered ESP32 devices"""
        ports = await self.discover_devices()

        if not ports:
            return False

        connected_count = 0

        for port in ports:
            try:
                # Try to connect to device
                ser = serial.Serial(port, self.baudrate, timeout=1)

                # Send a test command to identify the device
                ser.write(b'\n')  # Wake up device
                await asyncio.sleep(0.5)

                # Read a few lines to identify device
                device_name = f"ESP32-{port.split('/')[-1]}"  # Default name

                for _ in range(5):  # Try to read device name from logs
                    if ser.in_waiting > 0:
                        line = ser.readline().decode('utf-8', errors='ignore').strip()
                        if 'HORNETT_ESPNOW_MAIN' in line or 'ESP32' in line:
                            # Try to extract device name from logs
                            name_match = re.search(r'(ESP32[^:]*)', line)
                            if name_match:
                                device_name = name_match.group(1)
                            break
                    await asyncio.sleep(0.1)

                # Store device connection
                self.devices[port] = DeviceConnection(
                    port=port,
                    device_name=device_name,
                    serial_conn=ser,
                    last_seen=datetime.now(),
                    is_connected=True
                )

                connected_count += 1
                logger.info(f"✅ Connected to {device_name} on {port}")

            except Exception as e:
                logger.error(f"❌ Failed to connect to {port}: {e}")
                continue

        if connected_count > 0:
            logger.info(f"🎯 Successfully connected to {connected_count} devices")
            return True
        else:
            logger.error("❌ Failed to connect to any devices")
            return False

    async def start_load_test_on_devices(self, phase: int = 0) -> bool:
        """Send load test start command to all devices"""
        if not self.devices:
            logger.error("❌ No devices connected")
            return False

        logger.info(f"🚀 Starting load test on all devices - Phase: {phase}")

        success_count = 0
        for port, device in self.devices.items():
            if not device.is_connected or not device.serial_conn:
                continue

            try:
                # Send load test start command (you'd define this protocol)
                command = f"LOAD_TEST_START {phase}\n"
                device.serial_conn.write(command.encode())

                logger.info(f"📡 Sent start command to {device.device_name}")
                success_count += 1

            except Exception as e:
                logger.error(f"❌ Failed to start test on {device.device_name}: {e}")
                device.is_connected = False

        return success_count > 0

    async def collect_real_metrics(self) -> Dict[str, Dict]:
        """Collect actual metrics from all connected devices"""
        if not self.devices:
            return {}

        device_metrics = {}

        for port, device in self.devices.items():
            if not device.is_connected or not device.serial_conn:
                continue

            try:
                metrics = await self._collect_device_metrics(device)
                if metrics:
                    device_metrics[device.device_name] = metrics
                    device.last_seen = datetime.now()

            except Exception as e:
                logger.error(f"❌ Failed to collect metrics from {device.device_name}: {e}")
                device.is_connected = False

        return device_metrics

    async def _collect_device_metrics(self, device: DeviceConnection) -> Optional[Dict]:
        """Collect metrics from a single device"""
        if not device.serial_conn or not device.serial_conn.is_open:
            return None

        metrics = {
            'device_name': device.device_name,
            'timestamp': datetime.now(),
            'latency_p95_us': 0,
            'throughput_kbps': 0,
            'packet_loss_rate': 0,
            'heap_free_bytes': 0,
            'frames_sent': 0,
            'frames_received': 0,
            'last_sent_seq': 0,
            'last_received_seq': 0,
            'errors': 0
        }

        try:
            # Read available serial data with longer collection window
            lines_read = 0
            collection_start = time.time()
            logger.debug(f"🔍 Starting metrics collection for {device.device_name}")

            # Allow up to 2 seconds to collect data, read up to 50 lines
            while (time.time() - collection_start < 2.0) and lines_read < 50:
                if device.serial_conn.in_waiting > 0:
                    line = device.serial_conn.readline().decode('utf-8', errors='ignore').strip()
                    lines_read += 1

                    if not line:
                        continue
                else:
                    # Small sleep if no data available yet
                    await asyncio.sleep(0.1)
                    continue

                # Parse pure JSON structured logging (starts with "{")
                if line.strip().startswith('{'):
                    try:
                        json_data = json.loads(line.strip())
                        json_type = json_data.get('type')
                        device_id = json_data.get('device', 'unknown')

                        if json_type == 'metrics':
                            # Parse performance metrics
                            metrics['frames_sent'] = json_data.get('frames_sent', metrics['frames_sent'])
                            metrics['frames_received'] = json_data.get('frames_received', metrics['frames_received'])
                            metrics['latency_p95_us'] = json_data.get('latency_us', metrics['latency_p95_us'])
                            metrics['heap_free_bytes'] = json_data.get('heap_free_bytes', metrics['heap_free_bytes'])
                            metrics['errors'] = json_data.get('errors', metrics['errors'])
                            logger.debug(f"📊 {device.device_name} (dev:{device_id}): JSON metrics - sent:{json_data.get('frames_sent', 0)} recv:{json_data.get('frames_received', 0)} lat:{json_data.get('latency_us', 0)}μs")

                        elif json_type == 'audio_frame':
                            # Parse audio frame latency
                            latency_us = json_data.get('latency_us', 0)
                            if latency_us > 0 and latency_us < 50000:  # Valid latency range
                                metrics['latency_p95_us'] = latency_us
                                logger.debug(f"📊 {device.device_name} (dev:{device_id}): Audio frame latency: {latency_us}μs")

                        elif json_type == 'audio_received':
                            # Parse structured audio received events
                            seq = json_data.get('seq', 0)
                            codec = json_data.get('codec', 'unknown')
                            size = json_data.get('size', 0)
                            metrics['frames_received'] += 1
                            logger.debug(f"📊 {device.device_name} (dev:{device_id}): Audio received - seq:{seq} codec:{codec} size:{size}")

                        elif json_type == 'status':
                            # Parse status messages
                            message = json_data.get('message', '')
                            level = json_data.get('level', 'info')
                            logger.debug(f"📊 {device.device_name} (dev:{device_id}): Status [{level}]: {message}")

                    except (json.JSONDecodeError, ValueError) as e:
                        logger.debug(f"⚠️ {device.device_name}: Non-JSON line or parse error: {str(e)[:50]}...")

                # Legacy parsing support (for old prefix-based format)
                elif 'JSON_METRICS:' in line or 'JSON_AUDIO:' in line or 'JSON_STATUS:' in line:
                    logger.debug(f"📊 {device.device_name}: Using legacy JSON parsing")
                    # Handle old format if needed for backwards compatibility

                # Fallback: Parse legacy text format for backwards compatibility
                elif '📊 Audio Stats:' in line:
                    # Example: "I (29881835) HORNETT_ESPNOW_MAIN: 📊 Audio Stats: Sent: 1071950, Received: 2130543"
                    sent_match = re.search(r'Sent:\s*(\d+)', line)
                    recv_match = re.search(r'Received:\s*(\d+)', line)
                    if sent_match:
                        metrics['frames_sent'] = int(sent_match.group(1))
                    if recv_match:
                        metrics['frames_received'] = int(recv_match.group(1))

                elif '🎧 AUDIO_FRAME' in line and 'latency:' in line:
                    # Legacy latency parsing as fallback
                    if 'latency:INVALID' not in line:
                        latency_match = re.search(r'latency:(\d+)us', line)
                        if latency_match:
                            latency_us = int(latency_match.group(1))
                            if latency_us < 50000:  # Valid latency range
                                metrics['latency_p95_us'] = latency_us

                # Look for heap memory data (may be from different log source)
                elif ('Memory:' in line and 'bytes free' in line) or ('heap' in line.lower() and 'free' in line.lower()):
                    # Example: "🧠 Memory: 237640 bytes free" or similar patterns
                    memory_match = re.search(r'(\d+)\s*bytes?\s*free', line, re.IGNORECASE)
                    if memory_match:
                        metrics['heap_free_bytes'] = int(memory_match.group(1))

                elif 'ERROR' in line or 'FAIL' in line:
                    metrics['errors'] += 1

            # Calculate derived metrics
            if metrics['frames_sent'] > 0:
                metrics['packet_loss_rate'] = max(0,
                    (metrics['frames_sent'] - metrics['frames_received']) * 100.0 / metrics['frames_sent'])

            # Estimate throughput (simplified)
            if metrics['frames_sent'] > 0:
                metrics['throughput_kbps'] = metrics['frames_sent'] * 160 * 8 / 1024 / 60  # Per minute

            logger.debug(f"📊 {device.device_name} metrics: sent={metrics['frames_sent']}, recv={metrics['frames_received']}, heap={metrics['heap_free_bytes']}, lines_read={lines_read}")
            return metrics

        except Exception as e:
            logger.error(f"❌ Error parsing metrics from {device.device_name}: {e}")
            return None

    async def send_phase_change(self, new_phase: int) -> bool:
        """Send phase change command to all devices"""
        if not self.devices:
            return False

        logger.info(f"🔄 Sending phase change to all devices: Phase {new_phase}")

        success_count = 0
        for port, device in self.devices.items():
            if not device.is_connected or not device.serial_conn:
                continue

            try:
                command = f"LOAD_TEST_PHASE {new_phase}\n"
                device.serial_conn.write(command.encode())
                success_count += 1

            except Exception as e:
                logger.error(f"❌ Failed to send phase change to {device.device_name}: {e}")

        return success_count > 0

    async def stop_load_test(self) -> bool:
        """Stop load test on all devices"""
        if not self.devices:
            return False

        logger.info("🛑 Stopping load test on all devices")

        for port, device in self.devices.items():
            if device.is_connected and device.serial_conn:
                try:
                    device.serial_conn.write(b"LOAD_TEST_STOP\n")
                except Exception as e:
                    logger.error(f"❌ Failed to stop test on {device.device_name}: {e}")

        return True

    def disconnect_all(self):
        """Disconnect from all devices"""
        logger.info("🔌 Disconnecting from all devices")

        for port, device in self.devices.items():
            if device.serial_conn and device.serial_conn.is_open:
                try:
                    device.serial_conn.close()
                except Exception as e:
                    logger.error(f"❌ Error closing connection to {device.device_name}: {e}")

        self.devices.clear()

    def get_connected_devices(self) -> List[str]:
        """Get list of currently connected device names"""
        return [device.device_name for device in self.devices.values() if device.is_connected]


# Example usage for integration testing
async def test_real_device_interface():
    """Test the real device interface"""
    interface = RealDeviceInterface()

    # Connect to devices
    if await interface.connect_to_devices():
        print("✅ Connected to devices")

        # Start load test
        if await interface.start_load_test_on_devices(0):
            print("🚀 Load test started")

            # Collect metrics for 30 seconds
            for i in range(30):
                metrics = await interface.collect_real_metrics()
                if metrics:
                    for device_name, device_metrics in metrics.items():
                        print(f"📊 {device_name}: Latency {device_metrics['latency_p95_us']}μs, "
                              f"Frames {device_metrics['frames_sent']}, "
                              f"Heap {device_metrics['heap_free_bytes']} bytes")

                await asyncio.sleep(1)

            # Stop test
            await interface.stop_load_test()

        # Disconnect
        interface.disconnect_all()
    else:
        print("❌ Failed to connect to devices")

if __name__ == "__main__":
    asyncio.run(test_real_device_interface())