#!/bin/bash
# Flash mixed ESP32-S3 devices with appropriate firmware configurations
# Supports ESP32-S3-Zero and ESP32-S3-TFT-Feather devices

echo "🔧 Mixed ESP32-S3 Device Flash Script"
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
echo "🔍 Device Type Selection"
echo "======================="
echo "1. ESP32-S3-Zero (existing devices)"
echo "2. ESP32-S3-TFT-Feather (new devices)"
echo

# Interactive device type assignment
declare -A device_types
for device in "${devices[@]}"; do
    device_name=$(basename "$device")
    echo -n "Device type for $device_name (1=Zero, 2=TFT-Feather): "
    read -r choice

    case $choice in
        1)
            device_types[$device]="zero"
            echo "  ✓ $device_name → ESP32-S3-Zero"
            ;;
        2)
            device_types[$device]="tft"
            echo "  ✓ $device_name → ESP32-S3-TFT-Feather"
            ;;
        *)
            echo "  ❌ Invalid choice. Defaulting to ESP32-S3-Zero"
            device_types[$device]="zero"
            ;;
    esac
done

echo
echo "🚀 Starting flash process..."
echo "================================"

# Flash each device with appropriate configuration
success_count=0
fail_count=0

for device in "${devices[@]}"; do
    device_name=$(basename "$device")
    device_type=${device_types[$device]}

    echo
    echo "📤 Flashing $device_name ($device_type)..."
    echo "----------------------------------------"

    # Set appropriate sdkconfig based on device type
    if [ "$device_type" = "tft" ]; then
        config_file="sdkconfig.defaults.esp32s3_tft"
        echo "🎨 Using TFT Feather configuration: $config_file"

        # Copy TFT configuration and build
        cp "$config_file" sdkconfig.defaults
        idf.py reconfigure
    else
        config_file="sdkconfig.defaults.espnow"
        echo "🔧 Using Zero configuration: $config_file"

        # Copy Zero configuration and build
        cp "$config_file" sdkconfig.defaults
        idf.py reconfigure
    fi

    # Build and flash
    echo "🔨 Building firmware for $device_type..."
    if idf.py build; then
        echo "📤 Flashing $device_name..."
        if idf.py flash --port "$device"; then
            echo "✅ Successfully flashed $device_name"
            ((success_count++))
        else
            echo "❌ Failed to flash $device_name"
            ((fail_count++))
        fi
    else
        echo "❌ Failed to build firmware for $device_name"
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
    echo "🎉 All devices flashed successfully!"
    echo "💡 Wait a few seconds for devices to boot, then check LED behavior"
    echo
    echo "🔍 Next Steps:"
    echo "   1. Check that all devices show up in device discovery"
    echo "   2. Run esp32-debugger to monitor 5-device network formation"
    echo "   3. Test mixed ESP32-S3 hardware compatibility"
else
    echo
    echo "⚠️  Some devices failed to flash. Check connections and try again."
    exit 1
fi