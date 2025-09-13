# Hornettcom Networking Test

Test the core mesh networking functionality using ESP32 Feather hardware. This validates that the networking stack works correctly.

## Hardware Setup

### Supported Devices
- **ESP32 Feather V2:** LED pin 13, Boot button pin 38
- **ESP32-S3-1.28 Round LCD:** LED pin 21, Boot button pin 0 (with built-in display)

## Finding Your Device Port

### Step 1: Connect Device and Find Port
```bash
# macOS - List USB serial devices
ls /dev/tty.* | grep -i usb

# Linux - List USB/ACM devices
ls /dev/tty* | grep -E "(USB|ACM)"

# Check USB device details (macOS)
system_profiler SPUSBDataType | grep -A 5 -B 5 -i "serial\|cp210\|ch340\|ftdi"
```

**Common device paths:**
- **macOS:** `/dev/tty.usbserial-*` or `/dev/tty.usbmodem*`
- **Linux:** `/dev/ttyUSB*` or `/dev/ttyACM*`
- **Windows:** `COM1`, `COM2`, etc.

### Step 2: Verify Device Detection
```bash
# Test if device responds (replace YOUR_PORT with actual port)
ls -la YOUR_PORT

# Example:
ls -la /dev/tty.usbmodem54ED0034851
ls -la /dev/tty.usbserial-59690894371
```

## Building and Flashing

### For ESP32 Feather V2 (Default)
```bash
cd examples/networking_test
source ~/projects/personal/esp-idf/export.sh

# Build and flash (replace YOUR_PORT)
idf.py build
idf.py -p YOUR_PORT flash monitor
```

### For ESP32-S3-1.28 Round LCD
```bash
cd examples/networking_test
source ~/projects/personal/esp-idf/export.sh

# Configure for ESP32-S3-1.28
idf.py menuconfig
# Navigate to: "Hornett Network Test Configuration"
# Enable: "Build for ESP32-S3-1.28 Round LCD Display"

# Build and flash (replace YOUR_PORT)
idf.py build
idf.py -p YOUR_PORT flash monitor
```

### Troubleshooting Flash Issues

**If flash fails with "port busy" or "connection failed":**

1. **Manual boot mode:** Hold BOOT button, press RESET briefly, release BOOT
2. **Check permissions (Linux):** `sudo chmod 666 /dev/ttyUSB0`
3. **Close other programs:** Arduino IDE, PlatformIO, other terminals
4. **Try different USB cable:** Some cables are power-only

**Driver issues (macOS):**
- **CH340 chips:** Download driver from WCH website
- **CP210x chips:** Usually work with built-in macOS drivers

## Expected Behavior

### Startup Sequence
1. **5 LED blinks** - Device starting up
2. **3 LED blinks** - Mesh network started
3. **5 long blinks** - Successfully connected to mesh
4. **2 blinks** - Other device discovered

### Normal Operation
- **Every 5 seconds:** PING/PONG test between devices
- **Every 10 seconds:** Heartbeat messages
- **Every 30 seconds:** Statistics printed to console
- **Button press:** Immediate network test with 3 LED blinks

### Serial Output Example
```
I (12345) HORNETT_NET_TEST: 🚀 Hornettcom Network Stack Test  
I (12350) HORNETT_NET_TEST: 🚀 Device: Feather-Test (ESP32-Feather-V2)
# OR for ESP32-S3-1.28:
I (12350) HORNETT_NET_TEST: 🚀 Device: ESP32S3-128-Test (ESP32-S3-1.28-LCD)
I (15200) HORNETT_NET_TEST: 🔗 Parent connected - Feather-Test, layer: 2
I (15250) HORNETT_NET_TEST: 🔍 Device discovered: Feather-Test-2 RSSI: -45
I (20100) HORNETT_NET_TEST: 📤 Sent PING message #1 to aa:bb:cc:dd:ee:ff
I (20150) HORNETT_NET_TEST: 📥 Received PONG from ESP32-Feather-V2 seq:1 latency:42ms
I (50000) HORNETT_NET_TEST: 📊 === NETWORK STATISTICS ===
I (50005) HORNETT_NET_TEST: 📊 Device: Feather-Test (ESP32-Feather-V2)
I (50010) HORNETT_NET_TEST: 📊 Discovered devices: 1
I (50015) HORNETT_NET_TEST: 📊 Messages sent: 12
I (50020) HORNETT_NET_TEST: 📊 Messages received: 11  
I (50025) HORNETT_NET_TEST: 📊 PING responses: 10
I (50030) HORNETT_NET_TEST: 📊 Success rate: 91.7%
```

## LED Status Indicators

### Freenove ESP32-S3 Kit LED Patterns:
- **5 fast blinks:** Device startup
- **3 medium blinks:** Mesh started
- **5 slow blinks:** Connected to mesh network
- **2 quick blinks:** Device discovered
- **1 brief flash:** Message sent/received
- **3 long blinks:** Button test activated
- **10 rapid blinks:** Error - no mesh connection

### Feather V2 LED Patterns:
Same patterns using built-in LED on pin 13.

## Network Tests Performed

### 1. Device Discovery
- Automatic discovery of other Hornettcom devices
- RSSI measurement and signal strength reporting
- Device type identification (Freenove vs Feather)

### 2. PING/PONG Testing
- Round-trip latency measurement
- Message reliability testing
- Sequence number tracking

### 3. Heartbeat Monitoring
- Periodic "alive" messages between devices
- Connection health monitoring
- Device presence verification

### 4. Performance Metrics
- Message send/receive statistics
- Success rate calculation
- Latency measurements
- Device count tracking

### 5. Button Interaction Test
- Press boot button on either device
- Triggers immediate network test
- Visual feedback via LED patterns
- Tests manual network validation

## Troubleshooting

### No Mesh Connection (10 rapid LED blinks)
- **Check:** Both devices powered and within range (10-50 feet)
- **Check:** Same mesh configuration on both devices
- **Try:** Reset both devices and wait 30 seconds for mesh formation

### No Device Discovery (2 blinks never appear)
- **Check:** Devices are on same WiFi channel (channel 6)
- **Check:** Mesh network has formed (5 slow blinks occurred)  
- **Try:** Press button on one device to trigger discovery

### Poor Message Success Rate (<80%)
- **Check:** Distance between devices (move closer)
- **Check:** WiFi interference (change mesh channel)
- **Check:** Power supply stability (use USB power during testing)

### High Latency (>200ms)
- **Check:** Mesh network topology (direct vs multi-hop)
- **Check:** Device processing load (reduce log level)
- **Check:** WiFi interference from other devices

## Success Criteria

### ✅ Test Passes If:
- Both devices connect to mesh within 30 seconds
- Device discovery occurs within 60 seconds  
- PING/PONG messages have <100ms latency
- Success rate >90% over 5 minutes
- Button test triggers immediate response
- LED patterns match expected behavior

### ⚠️ Test Warnings If:
- Latency 100-200ms (acceptable but not optimal)
- Success rate 80-90% (borderline, check environment)
- Occasional device disconnections (mesh healing working)

### ❌ Test Fails If:
- No mesh connection after 2 minutes
- No device discovery after 5 minutes
- Success rate <80%
- Frequent disconnections
- No response to button presses

## What This Validates

### ✅ Networking Stack Components:
- ESP-WIFI-MESH initialization and configuration
- Device discovery and management
- Message routing and delivery
- Network statistics and monitoring
- Automatic mesh healing and recovery

### ✅ Hardware Compatibility:
- Freenove ESP32-S3 kit mesh networking
- Feather V2 mesh networking  
- GPIO control (LED and button)
- WiFi performance and range

### ✅ Software Architecture:
- Mesh discovery module functionality
- Event handling and callbacks
- Task management and timing
- Error handling and recovery

## Next Steps

Once this networking test passes successfully:

1. **Order TFT Feather + TLV320DAC3100** - networking proven to work
2. **Add audio components** - integrate TLV320DAC3100 for real audio
3. **Develop visual interface** - add TFT display functionality
4. **Integrate full system** - combine networking + audio + display

This test gives you confidence that the core Hornettcom mesh networking will work with your final hardware selection!