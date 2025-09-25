#!/bin/bash
# Diagnose ESP32-S3 devices to identify hardware types and connection issues

echo "🔍 ESP32-S3 Device Diagnostic Script"
echo "===================================="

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
echo "🔍 Device Analysis"
echo "=================="

for device in "${devices[@]}"; do
    device_name=$(basename "$device")
    echo
    echo "📋 Analyzing $device_name..."
    echo "----------------------------------------"

    # Try to get device info
    echo "🔌 Testing connection..."
    if timeout 10s esptool.py --port "$device" chip_id 2>/dev/null; then
        echo "✅ Connection successful"

        # Get detailed chip info
        echo "💾 Getting chip information..."
        esptool.py --port "$device" flash_id 2>/dev/null | grep -E "(Chip is|Crystal is|MAC|Flash size)"

    else
        echo "❌ Connection failed"
        echo "   This device may need manual reset or different flash mode"

        # Check if device is in download mode
        echo "🔄 Checking download mode..."
        if timeout 5s esptool.py --port "$device" --before no_reset chip_id 2>/dev/null >/dev/null; then
            echo "⚡ Device appears to be in download mode already"
        else
            echo "⚠️  Device may need manual reset to download mode"
            echo "   For ESP32-S3 TFT Feather:"
            echo "   1. Hold BOOT button"
            echo "   2. Press and release RESET button"
            echo "   3. Release BOOT button"
        fi
    fi

    # Check USB connection stability
    echo "🔗 USB connection check..."
    if [ -e "$device" ]; then
        echo "✅ USB device exists"
    else
        echo "❌ USB device disappeared"
    fi

    echo
done

echo "🛠️  Troubleshooting Tips:"
echo "========================"
echo "ESP32-S3 TFT Feather specific issues:"
echo "• These devices may need manual boot mode entry"
echo "• Hold BOOT + press RESET + release BOOT sequence"
echo "• Some require slower flash speeds: --baud 115200"
echo "• Try different USB cables/ports"
echo
echo "ESP32-S3 Zero devices:"
echo "• Usually auto-reset into download mode"
echo "• Check for loose connections"
echo
echo "General tips:"
echo "• Unplug and reconnect problematic devices"
echo "• Try flashing devices one at a time"
echo "• Use slower baud rates for unstable connections"