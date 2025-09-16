#!/bin/bash
# Flash all ESP32-S3-Zero devices with current firmware

echo "🔧 ESP32-S3-Zero Multi-Device Flash Script"
echo "=========================================="

# Set up ESP-IDF environment
echo "🌍 Setting up ESP-IDF environment..."
source ~/projects/personal/esp-idf/export.sh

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

echo
echo "📊 Flash Summary:"
echo "================"
echo "✅ Successful: $success_count device(s)"
echo "❌ Failed: $fail_count device(s)"

if [ $fail_count -eq 0 ]; then
    echo
    echo "🎉 All devices flashed successfully!"
    echo "💡 Wait a few seconds for devices to boot, then check LED behavior"
else
    echo
    echo "⚠️  Some devices failed to flash. Check connections and try again."
    exit 1
fi