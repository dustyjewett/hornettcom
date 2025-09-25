#!/bin/bash
# Flash all ESP32-S3 devices with TFT Feather configuration
# Use this if you want all devices to use the same (enhanced) configuration

echo "🔧 ESP32-S3 TFT Feather Flash Script (All Devices)"
echo "=================================================="

# Set up ESP-IDF environment
echo "🌍 Setting up ESP-IDF environment..."
source ~/projects/personal/esp-idf/export.sh

# Switch to TFT Feather configuration
echo "🎨 Switching to ESP32-S3 TFT Feather configuration..."
cp sdkconfig.defaults.esp32s3_tft sdkconfig.defaults
idf.py reconfigure

# Find all connected ESP32 devices
devices=($(ls /dev/cu.usbmodem* 2>/dev/null))

if [ ${#devices[@]} -eq 0 ]; then
    echo "❌ No ESP32 devices found"
    echo "   Make sure devices are connected and recognized by the system"
    exit 1
fi

echo "📱 Found ${#devices[@]} device(s):"
for i in "${!devices[@]}"; do
    echo "  $((i+1)). ${devices[i]}"
done

echo
echo "🚀 Starting flash process..."
echo "================================"

# Build firmware once
echo "🔨 Building TFT Feather firmware..."
if ! idf.py build; then
    echo "❌ Failed to build firmware"
    exit 1
fi

# Flash each device
success_count=0
fail_count=0

for device in "${devices[@]}"; do
    device_name=$(basename "$device")
    echo
    echo "📤 Flashing $device_name..."
    echo "----------------------------------------"

    # Flash the device
    if idf.py flash --port "$device"; then
        echo "✅ Successfully flashed $device_name"
        ((success_count++))
    else
        echo "❌ Failed to flash $device_name"
        ((fail_count++))
    fi
done

# Restore default configuration
echo
echo "🔄 Restoring default configuration..."
cp sdkconfig.defaults.espnow sdkconfig.defaults
idf.py reconfigure > /dev/null 2>&1

echo
echo "📊 Flash Summary:"
echo "================"
echo "✅ Successful: $success_count device(s)"
echo "❌ Failed: $fail_count device(s)"

if [ $fail_count -eq 0 ]; then
    echo
    echo "🎉 All devices flashed successfully with TFT Feather configuration!"
    echo "💡 Wait a few seconds for devices to boot, then check LED behavior"
    echo
    echo "🔍 Next Steps:"
    echo "   1. Check that all 5 devices show up in device discovery"
    echo "   2. Run esp32-debugger to monitor 5-device network formation"
    echo "   3. Test Phase 5.1 network scaling functionality"
else
    echo
    echo "⚠️  Some devices failed to flash. Check connections and try again."
    exit 1
fi