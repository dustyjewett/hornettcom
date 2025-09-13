# Hornettcom Quick Start - Test Now with Existing Hardware! 

## ⚡ 30-Minute Network Test

Test your Hornettcom mesh networking **right now** using your existing hardware:
- **Multiple Adafruit ESP32 Feather V2 devices**

No additional hardware required - just power and USB cables!

## 🎯 What This Test Proves

✅ **Mesh networking works** with your hardware  
✅ **Device discovery** functions correctly  
✅ **Message routing** has good latency  
✅ **Network healing** recovers from failures  
✅ **Core architecture** is ready for audio integration  

## 🚀 Setup Steps (5 minutes)

### 1. Install ESP-IDF (Latest Stable Version)
```bash
# Clone ESP-IDF v5.5.1 (latest stable as of 2024)
git clone -b v5.5.1 --recursive https://github.com/espressif/esp-idf.git esp-idf
cd esp-idf
./install.sh esp32,esp32s3
source export.sh  # Add to your shell profile

# Verify installation
idf.py --version  # Should show v5.5.1
```

### 2. Find Your Device Serial Ports
```bash
# Find connected ESP32 devices
ls /dev/tty* | grep -E "(USB|ACM)"

# Or use system_profiler on macOS to see USB devices:
system_profiler SPUSBDataType | grep -A 10 -B 5 "CP210\|CH340\|FT232\|ESP32"

# Or use dmesg on Linux to see recently connected devices:
dmesg | tail -20 | grep -i "usb\|tty"

# Common device paths:
# macOS: /dev/tty.usbserial-* or /dev/tty.SLAB_USBtoUART
# Linux: /dev/ttyUSB* or /dev/ttyACM*
# Windows: COM1, COM2, etc.
```

### 3. Clone Hornettcom and Build
```bash
# Clone your Hornettcom repository
git clone <your-hornettcom-repo>
cd hornettcom/examples/networking_test

# Activate ESP-IDF environment (adjust path to match your installation)
source ~/projects/personal/esp-idf/export.sh

# Build for Freenove device (Terminal 1):
idf.py build -D CONFIG_DEVICE_FREENOVE=y

# Build for Feather device (Terminal 2, in separate directory copy):
# cp -r ../networking_test ../networking_test_feather
# cd ../networking_test_feather
idf.py build  # (Freenove option disabled by default)
```

### 4. Flash and Monitor Devices

⚠️ **Important**: ESP32 devices enter flash mode automatically when `idf.py flash` is run. You should NOT need to manually hold buttons.

```bash
# For Freenove device (Terminal 1):
# Replace YOUR_PORT with actual port from step 2
idf.py -p YOUR_PORT flash monitor

# Examples based on your system:
# macOS: idf.py -p /dev/tty.usbserial-0001 flash monitor
# Linux: idf.py -p /dev/ttyUSB0 flash monitor

# For Feather device (Terminal 2):
idf.py -p YOUR_OTHER_PORT flash monitor
```

### 🔧 Troubleshooting Flash Issues

**If flash fails with "port busy" or "port not found":**

1. **Check port exists**: `ls /dev/tty*USB*` (Linux/macOS)
2. **Check permissions**: `sudo chmod 666 /dev/ttyUSB0` (Linux)
3. **Close other programs**: Arduino IDE, PlatformIO, other terminals
4. **Try different cable**: Some USB cables are power-only
5. **Manual flash mode** (if auto-detection fails):
   - Hold **BOOT** button on device
   - Press **RESET** button briefly while holding BOOT
   - Release BOOT button
   - Device should now be in flash mode (LED may dim)
   - Run `idf.py -p YOUR_PORT flash` within 10 seconds

**If device not detected:**
```bash
# Check if USB-to-serial driver is loaded (Linux):
lsmod | grep cp210x
lsmod | grep ch341

# Install drivers if needed (Ubuntu/Debian):
sudo apt install linux-modules-extra-$(uname -r)

# Check device manager on Windows or About This Mac > System Report > USB on macOS
```

## 📡 Expected Test Results (10 minutes)

### Startup (30 seconds)
```
🚀 Hornettcom Network Stack Test
🚀 Device: Freenove-Test (ESP32-S3-Freenove)
🔗 Parent connected - layer: 1
🔍 Device discovered: Feather-Test RSSI: -45
```

### Operation (5 minutes)
```
📤 Sent PING message #1 to aa:bb:cc:dd:ee:ff
📥 Received PONG from ESP32-Feather-V2 seq:1 latency:42ms
📊 Success rate: 95.2%
```

### Visual Feedback
- **Freenove:** LED blinks show network status
- **Feather:** LED on pin 13 mirrors status
- **Button press:** Triggers immediate network test

## 🎛️ Interactive Testing (15 minutes)

### Test 1: Basic Connectivity
- **Watch for:** 5 slow LED blinks on both devices (mesh connected)
- **Success:** Devices discover each other within 60 seconds

### Test 2: Message Reliability  
- **Watch for:** PING/PONG messages every 5 seconds
- **Success:** >90% success rate, <100ms latency

### Test 3: Button Response
- **Action:** Press boot button on either device
- **Success:** 3 LED blinks + immediate network test

### Test 4: Range Testing
- **Action:** Move devices apart (10, 20, 50 feet)  
- **Success:** Mesh maintains connection, adapts to signal strength

### Test 5: Recovery Testing
- **Action:** Power off one device for 30 seconds, power back on
- **Success:** Automatic reconnection within 60 seconds

## 📊 Success Criteria

### ✅ PASS - Ready for Audio Integration
- Mesh forms in <30 seconds
- Device discovery in <60 seconds  
- Latency <100ms
- Success rate >90%
- Button response immediate
- Recovery after disconnect

### ⚠️ MARGINAL - May need tuning
- Latency 100-200ms (check environment)
- Success rate 80-90% (reduce interference)
- Slow recovery (check power supply)

### ❌ FAIL - Need troubleshooting
- No mesh connection (check hardware/power)
- No device discovery (check WiFi interference)  
- High packet loss (check distance/obstacles)

## 🔧 Quick Fixes

### No Mesh Connection
```bash
# Check WiFi interference
idf.py menuconfig
# WiFi → WiFi country code → Set to your country
# Mesh → Channel → Try channel 1 or 11 instead of 6

# Rebuild and test
idf.py build flash
```

### Poor Performance  
```bash
# Reduce log level for better performance
idf.py menuconfig  
# Component config → Log output → Error level only

# Test at closer range (5-10 feet initially)
```

## 📋 Test Results Template

**Date:** ___________  
**ESP-IDF Version:** v5.5.1

| Test | Freenove Result | Feather Result | Pass/Fail |
|------|----------------|----------------|-----------|
| Mesh Connection Time | ______ sec | ______ sec | _______ |
| Device Discovery Time | ______ sec | ______ sec | _______ |
| Average Latency | ______ ms | ______ ms | _______ |
| Success Rate | ______ % | ______ % | _______ |
| Button Response | ______ | ______ | _______ |
| Range Test (50ft) | ______ | ______ | _______ |

**Notes:**
```
_____________________________________________
_____________________________________________
_____________________________________________
```

## 🎉 Next Steps After Successful Test

### ✅ If Test Passes:
1. **Order Hardware:** ESP32-S3 Reverse TFT Feather + TLV320DAC3100
2. **Plan Audio:** Review advanced_intercom example
3. **Start Development:** Begin Phase 4 audio implementation

### 🔧 If Test Needs Work:
1. **Optimize Network:** Adjust channels, reduce interference
2. **Check Hardware:** Verify power supplies, connections
3. **Update Environment:** ESP-IDF version, WiFi settings
4. **Retry Test:** Fix issues and retest before hardware purchase

## 💡 Pro Tips

- **Use separate terminals** for each device's serial monitor
- **Test at different times** - WiFi congestion varies throughout day  
- **Try different locations** - some areas have less 2.4GHz interference
- **Check power supplies** - weak USB power can cause connection issues
- **Document results** - helps with future troubleshooting

This 30-minute test validates that your Hornettcom networking foundation is solid before investing in additional hardware!