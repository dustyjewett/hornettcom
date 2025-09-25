#!/bin/bash
# Flash ESP32-S3 TFT Feather devices with special handling for boot mode

echo "🪶 ESP32-S3 TFT Feather Flash Script"
echo "===================================="

# Set up ESP-IDF environment
echo "🌍 Setting up ESP-IDF environment..."
source ~/projects/personal/esp-idf/export.sh

# Switch to TFT Feather configuration
echo "🎨 Switching to ESP32-S3 TFT Feather configuration..."
cp sdkconfig.defaults.esp32s3_tft sdkconfig.defaults
idf.py reconfigure

# Build firmware
echo "🔨 Building TFT Feather firmware..."
if ! idf.py build; then
    echo "❌ Failed to build firmware"
    exit 1
fi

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
echo "🪶 ESP32-S3 TFT Feather Boot Mode Instructions"
echo "=============================================="
echo "Some ESP32-S3 TFT Feather devices need manual boot mode entry:"
echo "1. Hold the BOOT button on the device"
echo "2. Press and release the RESET button (while holding BOOT)"
echo "3. Release the BOOT button"
echo "4. The device should now be in download mode"
echo

# Flash each device with TFT Feather-specific handling
success_count=0
fail_count=0

for device in "${devices[@]}"; do
    device_name=$(basename "$device")
    echo
    echo "📤 Preparing to flash $device_name..."
    echo "----------------------------------------"

    # Test connection first
    echo "🔌 Testing connection to $device_name..."
    if timeout 5s esptool.py --port "$device" chip_id >/dev/null 2>&1; then
        echo "✅ Device $device_name is ready for flashing"

        # Flash with TFT Feather-optimized settings
        echo "📤 Flashing $device_name with slower, more reliable settings..."
        if idf.py flash --port "$device" --baud 460800; then
            echo "✅ Successfully flashed $device_name"
            ((success_count++))
        else
            echo "⚠️  Standard flash failed, trying slower speed..."
            if idf.py flash --port "$device" --baud 115200; then
                echo "✅ Successfully flashed $device_name (slow speed)"
                ((success_count++))
            else
                echo "❌ Failed to flash $device_name"
                ((fail_count++))
            fi
        fi
    else
        echo "❌ Cannot connect to $device_name"
        echo "   Please put this device in boot mode and try again:"
        echo "   1. Hold BOOT button"
        echo "   2. Press RESET button"
        echo "   3. Release BOOT button"
        echo
        read -p "   Press Enter when ready, or 's' to skip: " choice

        if [ "$choice" != "s" ]; then
            echo "🔄 Retrying flash for $device_name..."
            if idf.py flash --port "$device" --baud 115200; then
                echo "✅ Successfully flashed $device_name after manual boot"
                ((success_count++))
            else
                echo "❌ Failed to flash $device_name even after manual boot"
                ((fail_count++))
            fi
        else
            echo "⏭️  Skipped $device_name"
            ((fail_count++))
        fi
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
echo "❌ Failed/Skipped: $fail_count device(s)"

if [ $fail_count -eq 0 ]; then
    echo
    echo "🎉 All devices flashed successfully!"
    echo "💡 Wait a few seconds for devices to boot, then check LED behavior"
else
    echo
    echo "⚠️  Some devices failed to flash."
    echo "   Common solutions for ESP32-S3 TFT Feather:"
    echo "   • Try different USB cable"
    echo "   • Use different USB port"
    echo "   • Ensure manual boot mode entry"
    echo "   • Check device is not in use by another program"
fi