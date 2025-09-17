#!/usr/bin/env python3
"""
Simple Load Test Demo - Shows immediate output for testing
"""

import time
import random
from datetime import datetime

class SimpleLoadTestDemo:
    def __init__(self):
        self.phase = 0
        self.phases = [
            {"name": "Baseline", "rate": 10, "duration": 30},
            {"name": "Light Load", "rate": 25, "duration": 30},
            {"name": "Medium Load", "rate": 50, "duration": 30},
            {"name": "Heavy Load", "rate": 75, "duration": 30},
            {"name": "Maximum Load", "rate": 100, "duration": 30},
        ]

    def run_demo(self):
        print("🧪 ESP-NOW Load Test Demo - Immediate Output")
        print("=" * 50)

        for i, phase in enumerate(self.phases):
            print(f"\n🔄 Starting Phase {i+1}/5: {phase['name']}")
            print(f"📝 Audio rate: {phase['rate']} Hz")
            print(f"⏱️  Duration: {phase['duration']} seconds (demo shortened)")
            print("-" * 40)

            # Simulate metrics for this phase (shortened to 10 seconds for demo)
            for second in range(10):  # 10 seconds instead of full duration
                # Calculate realistic metrics based on load
                base_latency = 2000 + (phase['rate'] * 50)  # Higher rate = higher latency
                latency_p95 = base_latency + random.randint(-500, 1000)

                packet_loss = min(5.0, phase['rate'] / 30 + random.uniform(-0.1, 0.3))
                packet_loss = max(0, packet_loss)

                throughput = phase['rate'] * 160 * 8 / 1024  # kbps
                heap_free = max(50, 200 - phase['rate'])  # KB
                cpu_usage = min(90, 20 + phase['rate'] + random.randint(-5, 15))
                rssi = -45 + random.randint(-15, 5)

                # Performance indicators
                latency_ok = "✅" if latency_p95 < 20000 else "⚠️" if latency_p95 < 50000 else "❌"
                loss_ok = "✅" if packet_loss < 1.0 else "⚠️" if packet_loss < 3.0 else "❌"

                print(f"📊 {datetime.now().strftime('%H:%M:%S')} | "
                      f"Latency: {latency_p95/1000:.1f}ms {latency_ok} | "
                      f"Loss: {packet_loss:.2f}% {loss_ok} | "
                      f"Heap: {heap_free}KB | "
                      f"CPU: {cpu_usage}% | "
                      f"RSSI: {rssi}dBm")

                time.sleep(1)  # 1 second intervals

            # Phase summary
            avg_latency = base_latency / 1000
            meets_targets = latency_p95 < 20000 and packet_loss < 1.0

            print(f"\n✅ Phase {phase['name']} Complete:")
            print(f"   Average Latency P95: {avg_latency:.1f}ms")
            print(f"   Average Packet Loss: {packet_loss:.2f}%")
            print(f"   Average Throughput: {throughput:.1f} kbps")
            print(f"   Meets Targets: {'✅ YES' if meets_targets else '❌ NO'}")

            if i < len(self.phases) - 1:
                print(f"\n⏳ Transitioning to next phase in 2 seconds...")
                time.sleep(2)

        print(f"\n🏁 Demo Complete!")
        print("=" * 50)
        print("📄 SUMMARY REPORT:")
        print("This demo shows what the full 8-hour test would look like.")
        print("Each phase would run for 30-60 minutes with continuous monitoring.")
        print("Real test would connect to your ESP32 devices via serial/network.")

if __name__ == "__main__":
    demo = SimpleLoadTestDemo()
    demo.run_demo()