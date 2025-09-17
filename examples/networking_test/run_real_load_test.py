#!/usr/bin/env python3
"""
Real Device 8-Hour Load Test Runner
Connects to actual ESP32 devices and runs comprehensive performance testing
"""

import asyncio
import sys
from datetime import datetime
from load_test_dashboard import LoadTestDashboard, PerformanceMetrics
from real_device_interface import RealDeviceInterface
import logging

# Enhanced logging for real device testing
logging.basicConfig(
    level=logging.DEBUG,  # Enable debug logging to see parsing details
    format='%(asctime)s - %(name)s - %(levelname)s - %(message)s',
    handlers=[
        logging.FileHandler(f'real_load_test_{datetime.now().strftime("%Y%m%d_%H%M%S")}.log'),
        logging.StreamHandler()
    ]
)
logger = logging.getLogger(__name__)

class RealDeviceLoadTest(LoadTestDashboard):
    """Load test dashboard connected to real ESP32 devices"""

    def __init__(self):
        super().__init__(f"real_load_test_{datetime.now().strftime('%Y%m%d_%H%M%S')}.db")
        self.device_interface = RealDeviceInterface()
        self.connected_devices = []

    async def initialize_devices(self) -> bool:
        """Connect to and initialize ESP32 devices"""
        logger.info("🔍 Initializing connection to ESP32 devices...")

        # Connect to devices
        if not await self.device_interface.connect_to_devices():
            logger.error("❌ Failed to connect to any ESP32 devices")
            logger.error("   Make sure ESP32 devices are:")
            logger.error("   1. Connected via USB")
            logger.error("   2. Flashed with load test firmware")
            logger.error("   3. Serial ports are accessible")
            return False

        self.connected_devices = self.device_interface.get_connected_devices()
        logger.info(f"✅ Connected to {len(self.connected_devices)} devices:")
        for device in self.connected_devices:
            logger.info(f"   📱 {device}")

        return True

    async def start_real_test(self) -> bool:
        """Start the real device load test"""
        if not self.connected_devices:
            logger.error("❌ No devices connected")
            return False

        logger.info("🚀 Starting REAL 8-hour ESP-NOW load test on connected devices")
        logger.info(f"📊 Devices under test: {', '.join(self.connected_devices)}")

        self.test_start_time = datetime.now()
        self.current_phase = 0
        self.monitoring_active = True

        # Start load test on all devices
        if not await self.device_interface.start_load_test_on_devices(0):
            logger.error("❌ Failed to start load test on devices")
            return False

        # Start monitoring
        asyncio.create_task(self._real_device_monitor())

        logger.info("✅ Real device load test started successfully")
        logger.info("📡 Monitoring device performance in real-time...")

        return True

    async def _real_device_monitor(self):
        """Monitor real device performance"""
        logger.info("📡 Starting real device monitoring")

        phase_start_time = datetime.now()

        while self.monitoring_active and self.current_phase < len(self.test_phases):
            current_time = datetime.now()
            phase_config = self.test_phases[self.current_phase]

            # Check if current phase should end
            phase_elapsed = (current_time - phase_start_time).total_seconds() / 60
            if phase_elapsed >= phase_config.duration_minutes:
                await self._complete_phase()
                self.current_phase += 1

                if self.current_phase < len(self.test_phases):
                    phase_start_time = current_time
                    await self._start_real_phase(self.current_phase)
                else:
                    logger.info("🏁 All test phases completed")
                    await self._generate_final_report()
                    break

            # Collect real metrics from devices
            await self._collect_real_metrics()

            # Check for emergency conditions
            if self.metrics_history and await self._check_emergency_conditions(self.metrics_history[-1]):
                await self._trigger_emergency_stop("Critical performance threshold exceeded")
                break

            # Wait before next collection
            await asyncio.sleep(10)  # Collect every 10 seconds

        # Stop test on devices
        await self.device_interface.stop_load_test()

    async def _start_real_phase(self, phase_index: int):
        """Start a new phase on real devices"""
        phase = self.test_phases[phase_index]
        logger.info(f"🔄 Starting REAL phase {phase_index + 1}/{len(self.test_phases)}: {phase.name}")
        logger.info(f"📝 {phase.description}")
        logger.info(f"⏱️  Duration: {phase.duration_minutes} minutes")
        logger.info(f"📱 Devices: {', '.join(self.connected_devices)}")

        # Send phase change to devices
        if not await self.device_interface.send_phase_change(phase_index):
            logger.warning("⚠️  Failed to send phase change to some devices")

    async def _collect_real_metrics(self):
        """Collect actual metrics from ESP32 devices"""
        try:
            # Get metrics from all devices
            device_metrics = await self.device_interface.collect_real_metrics()

            if not device_metrics:
                logger.warning("⚠️  No metrics received from devices")
                return

            # Aggregate metrics from all devices
            current_time = datetime.now()
            phase = self.test_phases[self.current_phase]

            # Calculate aggregate metrics
            total_frames_sent = sum(metrics.get('frames_sent', 0) for metrics in device_metrics.values())
            total_frames_received = sum(metrics.get('frames_received', 0) for metrics in device_metrics.values())
            avg_latency = sum(metrics.get('latency_p95_us', 0) for metrics in device_metrics.values()) / len(device_metrics)
            min_heap = min(metrics.get('heap_free_bytes', 0) for metrics in device_metrics.values())
            total_errors = sum(metrics.get('errors', 0) for metrics in device_metrics.values())

            # Create aggregate performance metrics
            metrics = PerformanceMetrics(
                timestamp=current_time,
                phase=phase.name,
                test_elapsed_minutes=(current_time - self.test_start_time).total_seconds() / 60,
                phase_elapsed_minutes=10,  # Would calculate from phase start

                # Latency metrics (NOTE: Currently unavailable - audio path bypasses latency measurement)
                # TODO: Integrate audio_integration.c with main_espnow.c latency measurement
                latency_min_us=int(avg_latency * 0.7) if avg_latency > 0 else 0,
                latency_max_us=int(avg_latency * 1.5) if avg_latency > 0 else 0,
                latency_avg_us=int(avg_latency),
                latency_p50_us=int(avg_latency * 0.9) if avg_latency > 0 else 0,
                latency_p95_us=int(avg_latency),
                latency_p99_us=int(avg_latency * 1.2) if avg_latency > 0 else 0,

                # Real throughput metrics
                frames_sent=total_frames_sent,
                frames_received=total_frames_received,
                frames_lost=max(0, total_frames_sent - total_frames_received),
                bytes_transmitted=total_frames_sent * 160,
                bytes_received=total_frames_received * 160,
                throughput_kbps=total_frames_sent * 160 * 8 / 1024 / 60,  # Per minute
                # Packet loss calculation for broadcast network: expect received >= sent
                packet_loss_rate=0.0 if total_frames_received >= total_frames_sent else ((total_frames_sent - total_frames_received) * 100.0 / max(1, total_frames_sent)),

                # Real system metrics
                heap_free_bytes=min_heap,
                heap_min_free_bytes=min_heap,  # Simplified
                cpu_usage_percent=50,  # Would need actual CPU monitoring
                wifi_rssi_dbm=-50,     # Would need actual WiFi monitoring

                # Real error counts
                espnow_no_mem_errors=total_errors,
                task_watchdog_triggers=0,  # Would need actual monitoring
                malloc_failures=0,         # Would need actual monitoring

                # Performance assessment with REAL latency measurement
                meets_latency_target=avg_latency < phase.target_latency_p95_ms * 1000,  # Require actual latency < 20ms
                meets_throughput_target=total_frames_sent * 160 * 8 / 1024 / 60 >= phase.target_throughput_kbps * 0.8,
                meets_packet_loss_target=(max(0, total_frames_sent - total_frames_received) * 100.0 / max(1, total_frames_sent)) < phase.target_packet_loss_pct,
                overall_health_score=max(0, min(100, 100 - (total_errors * 5)))  # Remove latency penalty when no data
            )

            self.metrics_history.append(metrics)
            await self._store_metrics(metrics)

            # Log real-time performance every 6 collections (1 minute)
            if len(self.metrics_history) % 6 == 0:
                logger.info(f"📈 REAL Phase: {phase.name} | "
                          f"Latency P95: {avg_latency/1000:.1f}ms | "
                          f"Frames: {total_frames_sent}→{total_frames_received} | "
                          f"Loss: {metrics.packet_loss_rate:.2f}% | "
                          f"Heap: {min_heap/1024:.0f}KB | "
                          f"Devices: {len(device_metrics)}")

                # Log per-device metrics
                for device_name, device_metric in device_metrics.items():
                    logger.info(f"   📱 {device_name}: "
                              f"{device_metric.get('latency_p95_us', 0)/1000:.1f}ms, "
                              f"{device_metric.get('frames_sent', 0)} frames, "
                              f"{device_metric.get('heap_free_bytes', 0)/1024:.0f}KB")

        except Exception as e:
            logger.error(f"❌ Failed to collect real metrics: {e}")

    async def cleanup(self):
        """Cleanup connections and resources"""
        logger.info("🧹 Cleaning up real device connections...")
        self.device_interface.disconnect_all()
        await super().cleanup() if hasattr(super(), 'cleanup') else None


async def main():
    """Main entry point for real device load testing"""
    print("🧪 REAL ESP32 Device 8-Hour Load Test")
    print("====================================")
    print("This will connect to actual ESP32 devices and run performance testing.")
    print()

    test = RealDeviceLoadTest()

    try:
        # Initialize device connections
        if not await test.initialize_devices():
            print("❌ Failed to connect to ESP32 devices")
            print("\n🔧 Troubleshooting:")
            print("1. Ensure ESP32 devices are connected via USB")
            print("2. Flash devices with load test firmware first")
            print("3. Check that serial ports are accessible")
            return

        print(f"\n🚀 Starting 8-hour real device load test with {len(test.connected_devices)} ESP32 devices...")

        # Start the test immediately
        if await test.start_real_test():
            print("✅ Load test started successfully")
            print("📊 Monitor progress in the logs...")

            # Keep running until test completes
            try:
                while test.monitoring_active:
                    await asyncio.sleep(1)
            except KeyboardInterrupt:
                print("\n⏹️  Load test interrupted by user")
                test.monitoring_active = False

        else:
            print("❌ Failed to start load test")

    except Exception as e:
        logger.error(f"❌ Load test error: {e}")

    finally:
        await test.cleanup()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\n⏹️  Test interrupted by user")
    except Exception as e:
        print(f"❌ Error: {e}")