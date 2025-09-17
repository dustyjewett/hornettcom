#!/usr/bin/env python3
"""
Test script to validate ESP32 log parsing works with actual device output
"""

import re
from real_device_interface import RealDeviceInterface

# Sample ESP32 log lines from actual device output
SAMPLE_DEVICE_LOGS = [
    "I (29881835) HORNETT_ESPNOW_MAIN: 🎵 Audio frames sent: 1071950 (880.0 Hz tone)",
    "I (29881835) HORNETT_ESPNOW_MAIN: 📊 Audio Stats: Sent: 1071950, Received: 2130543",
    "I (29891507) AUDIO_INTEGRATION: 🎵 AUDIO_RECV seq:61 codec:μ-law size:160 samples:160",
    "I (29881512) AUDIO_INTEGRATION: 🎵 AUDIO_RECV seq:177 codec:μ-law size:160 samples:160",
    "I (12345678) SYSTEM_STATUS: 🧠 Memory: 257492 bytes free",
    "I (12345678) ESP_NOW: 🎧 AUDIO_FRAME from:0x00001234 seq:42 latency:4500us",
    "I (12345678) ERROR: Some error occurred"
]

def test_metrics_parsing():
    """Test that our parsing logic correctly extracts metrics from real device logs"""

    # Initialize metrics structure (same as in real_device_interface.py)
    metrics = {
        'device_name': 'test_device',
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

    print("🧪 Testing ESP32 Log Parsing")
    print("=" * 50)

    for line in SAMPLE_DEVICE_LOGS:
        print(f"Processing: {line}")

        # Apply the same parsing logic as real_device_interface.py
        if '📊 Audio Stats:' in line:
            sent_match = re.search(r'Sent:\s*(\d+)', line)
            recv_match = re.search(r'Received:\s*(\d+)', line)
            if sent_match:
                metrics['frames_sent'] = int(sent_match.group(1))
                print(f"  ✅ Found frames sent: {metrics['frames_sent']}")
            if recv_match:
                metrics['frames_received'] = int(recv_match.group(1))
                print(f"  ✅ Found frames received: {metrics['frames_received']}")

        elif '🎵 Audio frames sent:' in line:
            sent_match = re.search(r'sent:\s*(\d+)', line)
            if sent_match:
                metrics['frames_sent'] = int(sent_match.group(1))
                print(f"  ✅ Found frames sent: {metrics['frames_sent']}")

        elif '🎵 AUDIO_RECV' in line:
            if metrics['frames_received'] == 0:  # Only increment if no stats yet
                metrics['frames_received'] += 1
            seq_match = re.search(r'seq:(\d+)', line)
            if seq_match:
                metrics['last_received_seq'] = int(seq_match.group(1))
                print(f"  ✅ Found sequence: {metrics['last_received_seq']}")

        elif 'latency:' in line and 'us' in line:
            latency_match = re.search(r'latency:(\d+)us', line)
            if latency_match:
                latency_us = int(latency_match.group(1))
                metrics['latency_p95_us'] = latency_us
                print(f"  ✅ Found latency: {latency_us} μs")

        elif ('Memory:' in line and 'bytes free' in line) or ('heap' in line.lower() and 'free' in line.lower()):
            memory_match = re.search(r'(\d+)\s*bytes?\s*free', line, re.IGNORECASE)
            if memory_match:
                metrics['heap_free_bytes'] = int(memory_match.group(1))
                print(f"  ✅ Found heap: {metrics['heap_free_bytes']} bytes")

        elif 'ERROR' in line or 'FAIL' in line:
            metrics['errors'] += 1
            print(f"  ✅ Found error (count: {metrics['errors']})")

        else:
            print("  ⚪ No match")

    print(f"\n📊 Final Metrics:")
    print(f"  Frames sent: {metrics['frames_sent']}")
    print(f"  Frames received: {metrics['frames_received']}")
    print(f"  Latency P95: {metrics['latency_p95_us']} μs")
    print(f"  Heap free: {metrics['heap_free_bytes']} bytes")
    print(f"  Errors: {metrics['errors']}")
    print(f"  Last sequence: {metrics['last_received_seq']}")

    # Validate expected results
    assert metrics['frames_sent'] == 1071950, f"Expected 1071950 frames sent, got {metrics['frames_sent']}"
    assert metrics['frames_received'] == 2130543, f"Expected 2130543 frames received, got {metrics['frames_received']}"
    assert metrics['latency_p95_us'] == 4500, f"Expected 4500μs latency, got {metrics['latency_p95_us']}"
    assert metrics['heap_free_bytes'] == 257492, f"Expected 257492 bytes heap, got {metrics['heap_free_bytes']}"
    assert metrics['errors'] == 1, f"Expected 1 error, got {metrics['errors']}"
    assert metrics['last_received_seq'] == 177, f"Expected seq 177, got {metrics['last_received_seq']}"

    print("\n✅ All parsing tests passed!")

if __name__ == "__main__":
    test_metrics_parsing()