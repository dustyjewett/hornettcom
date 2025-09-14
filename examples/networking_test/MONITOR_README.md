# ESP32-S3-Zero Mesh Network Monitoring

This directory contains scripts to monitor multiple ESP32-S3-Zero devices running the networking test simultaneously.

## Available Scripts

### 1. Python Monitor (`monitor_devices.py`)
**Advanced monitoring with detailed features**

```bash
# Install required dependency first
pip3 install pyserial

# Then run the monitor
python3 monitor_devices.py
```

Features:
- Automatic device detection
- Color-coded output by message type
- MAC address extraction and display
- Timestamped output
- Thread-based monitoring for better performance

### 2. Shell Monitor (`monitor_devices.sh`)
**Simple alternative, works without Python dependencies**

```bash
./monitor_devices.sh
```

Features:
- Pure shell script (no Python required)
- Color-coded output per device
- Uses `screen` sessions if available
- Automatic cleanup on exit

## Usage

1. **Connect your ESP32-S3-Zero devices** to USB ports
2. **Flash both devices** with the networking test firmware:
   ```bash
   idf.py -p /dev/cu.usbmodem1101 flash
   ```
3. **Run the monitor script**:
   ```bash
   # Python version (recommended)
   python3 monitor_devices.py

   # OR shell version
   ./monitor_devices.sh
   ```
4. **Observe mesh network formation** - you should see:
   - Device initialization messages
   - WiFi and mesh startup logs
   - Device discovery between the two devices
   - Mesh network formation and communication

## Expected Output

When both devices are running, you should see:
- `🚀 Device: ESP32S3-Zero-Test (ESP32-S3-Zero)` from both devices
- Mesh initialization and self-organizing behavior
- Device discovery messages when devices find each other
- Communication between the mesh nodes

## Stopping the Monitor

Press `Ctrl+C` to stop monitoring. The scripts will automatically clean up background processes.

## Troubleshooting

- **No devices found**: Ensure ESP32-S3-Zero devices are connected and drivers are installed
- **Permission denied**: On some systems, you may need to run with `sudo`
- **Connection failed**: Try unplugging and reconnecting the devices
- **Partial output**: Some devices may need a reset (press the reset button) to start outputting

## Device Identification

The monitor will show:
- Device port (e.g., `/dev/cu.usbmodem1101`)
- MAC addresses (automatically extracted from logs)
- Timestamped output for debugging timing issues