#!/bin/bash
# Device Status Analysis Script
# Analyzes simple_monitor.sh output to determine device states

echo "🔬 Device Status Analysis"
echo "========================="

# Create temporary files to store device data
tmp_dir=$(mktemp -d)
trap "rm -rf $tmp_dir" EXIT

# Process input line by line
while IFS= read -r line; do
    # Skip non-message lines
    if [[ ! "$line" =~ ^\[.*\]\ cu\.usbmodem.*:\ .* ]]; then
        continue
    fi

    # Extract timestamp, device, and message
    if [[ "$line" =~ ^\[([0-9:]+)\]\ (cu\.usbmodem[0-9]+):\ (.*)$ ]]; then
        timestamp="${BASH_REMATCH[1]}"
        device="${BASH_REMATCH[2]}"
        message="${BASH_REMATCH[3]}"

        # Store latest message and timestamp for each device
        echo "$timestamp|$message" > "$tmp_dir/$device"

        # Also store status information if this is a status message
        if [[ "$message" =~ Status:.*Connected=([^,]+).*Root=([^,]+).*Layer=([0-9]+) ]]; then
            echo "$timestamp|STATUS|${BASH_REMATCH[1]}|${BASH_REMATCH[2]}|${BASH_REMATCH[3]}" > "$tmp_dir/${device}.status"
        fi

        # Store message statistics if found
        if [[ "$message" =~ Messages.*Sent:\ ([0-9]+).*Received:\ ([0-9]+) ]]; then
            echo "$timestamp|MSGS|${BASH_REMATCH[1]}|${BASH_REMATCH[2]}" > "$tmp_dir/${device}.msgs"
        fi
    fi
done

echo "📊 Analysis Results:"
echo "==================="

# Analyze each device
green_count=0
red_count=0
primary_count=0
unknown_count=0

for device_file in "$tmp_dir"/*; do
    if [[ ! -f "$device_file" ]]; then
        continue
    fi

    device=$(basename "$device_file")
    data=$(cat "$device_file")
    timestamp=$(echo "$data" | cut -d'|' -f1)
    message=$(echo "$data" | cut -d'|' -f2-)

    echo
    echo "🔹 Device: $device"
    echo "   Last seen: $timestamp"
    echo "   Last message: $message"

    # Determine device role and status from stored status files
    role="UNKNOWN"
    connected="UNKNOWN"
    layer="UNKNOWN"
    sent="UNKNOWN"
    received="UNKNOWN"
    discovered="UNKNOWN"

    # Read status information if available
    if [[ -f "$tmp_dir/${device}.status" ]]; then
        status_data=$(cat "$tmp_dir/${device}.status")
        if [[ "$status_data" =~ \|STATUS\|([^|]+)\|([^|]+)\|([^|]+) ]]; then
            connected="${BASH_REMATCH[1]}"
            role_flag="${BASH_REMATCH[2]}"
            layer="${BASH_REMATCH[3]}"

            if [[ "$role_flag" == "YES" ]]; then
                role="ROOT"
            else
                role="CHILD"
            fi
        fi
    fi

    # Read message statistics if available
    if [[ -f "$tmp_dir/${device}.msgs" ]]; then
        msgs_data=$(cat "$tmp_dir/${device}.msgs")
        if [[ "$msgs_data" =~ \|MSGS\|([^|]+)\|([^|]+) ]]; then
            sent="${BASH_REMATCH[1]}"
            received="${BASH_REMATCH[2]}"
        fi
    fi

    # Check for discovery activity in last message
    if [[ "$message" =~ Discovered\ devices:\ ([0-9]+) ]]; then
        discovered="${BASH_REMATCH[1]}"
    fi

    # Determine expected LED color based on role and connection
    if [[ "$role" == "ROOT" && "$connected" == "YES" ]]; then
        expected_led="🟢 GREEN"
        ((green_count++))
    elif [[ "$role" == "ROOT" && "$connected" == "NO" ]]; then
        expected_led="🔴 RED (root disconnected)"
        ((red_count++))
    elif [[ "$role" == "CHILD" && "$connected" == "YES" ]]; then
        expected_led="🔵🟡🟣🟩 PRIMARY COLOR"
        ((primary_count++))
    elif [[ "$connected" == "NO" ]]; then
        expected_led="🔴 RED (disconnected)"
        ((red_count++))
    else
        expected_led="❓ UNKNOWN"
        ((unknown_count++))
    fi

    echo "   Role: $role"
    echo "   Connected: $connected"
    echo "   Layer: $layer"
    echo "   Messages sent: $sent"
    echo "   Messages received: $received"
    echo "   Devices discovered: $discovered"
    echo "   Expected LED: $expected_led"
done

echo
echo "🎯 Summary:"
echo "=========="
echo "Expected LED colors:"
echo "  🟢 GREEN (connected root): $green_count"
echo "  🔵🟡🟣🟩 PRIMARY (connected children): $primary_count"
echo "  🔴 RED (disconnected): $red_count"
echo "  ❓ UNKNOWN/TRANSITIONING: $unknown_count"

# Overall assessment
if [[ $green_count -eq 1 && $primary_count -gt 0 && $red_count -eq 0 ]]; then
    echo
    echo "✅ MESH NETWORK STATUS: HEALTHY"
    echo "   - One root device (green LED)"
    echo "   - $primary_count child device(s) (primary color LEDs)"
    echo "   - All devices connected"
elif [[ $red_count -gt 0 ]]; then
    echo
    echo "❌ MESH NETWORK STATUS: ISSUES DETECTED"
    echo "   - $red_count device(s) showing RED (disconnected)"
    echo "   - Network formation may be incomplete"
else
    echo
    echo "⏳ MESH NETWORK STATUS: TRANSITIONING"
    echo "   - Devices may still be establishing connections"
fi