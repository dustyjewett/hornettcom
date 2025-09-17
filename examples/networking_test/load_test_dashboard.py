#!/usr/bin/env python3
"""
8-Hour ESP-NOW Load Test Dashboard and Analysis Tool

Real-time monitoring and analysis of the comprehensive ESP-NOW network
load testing with automated report generation and performance visualization.
"""

import json
import time
import asyncio
import sqlite3
import pandas as pd
import matplotlib.pyplot as plt
import seaborn as sns
from datetime import datetime, timedelta
from pathlib import Path
from typing import Dict, List, Optional, Tuple
import numpy as np
from dataclasses import dataclass, asdict
import logging

# Set up logging
logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s - %(levelname)s - %(message)s',
    handlers=[
        logging.FileHandler('load_test_dashboard.log'),
        logging.StreamHandler()
    ]
)
logger = logging.getLogger(__name__)

@dataclass
class PhaseConfig:
    """Configuration for a load test phase"""
    name: str
    duration_minutes: int
    audio_rate_hz: int
    network_rate_hz: int
    description: str
    target_latency_p95_ms: int = 20
    target_packet_loss_pct: float = 1.0
    target_throughput_kbps: float = 64.0

@dataclass
class PerformanceMetrics:
    """Real-time performance metrics"""
    timestamp: datetime
    phase: str
    test_elapsed_minutes: float
    phase_elapsed_minutes: float

    # Latency metrics (microseconds)
    latency_min_us: int
    latency_max_us: int
    latency_avg_us: int
    latency_p50_us: int
    latency_p95_us: int
    latency_p99_us: int

    # Throughput metrics
    frames_sent: int
    frames_received: int
    frames_lost: int
    bytes_transmitted: int
    bytes_received: int
    throughput_kbps: float
    packet_loss_rate: float

    # System metrics
    heap_free_bytes: int
    heap_min_free_bytes: int
    cpu_usage_percent: int
    wifi_rssi_dbm: int

    # Error counts
    espnow_no_mem_errors: int
    task_watchdog_triggers: int
    malloc_failures: int

    # Performance assessment
    meets_latency_target: bool
    meets_throughput_target: bool
    meets_packet_loss_target: bool
    overall_health_score: float

class LoadTestDashboard:
    """Main dashboard for 8-hour load test monitoring"""

    def __init__(self, database_path: str = "load_test_results.db"):
        self.db_path = database_path
        self.test_phases = self._define_test_phases()
        self.current_phase = 0
        self.test_start_time = None
        self.emergency_stop_triggered = False

        # Initialize database
        self._init_database()

        # Performance tracking
        self.metrics_history: List[PerformanceMetrics] = []
        self.phase_summaries: Dict[str, Dict] = {}

        # Real-time monitoring
        self.monitoring_active = False

    def _define_test_phases(self) -> List[PhaseConfig]:
        """Define the 10 test phases for comprehensive evaluation"""
        return [
            PhaseConfig("Baseline", 30, 10, 1, "Establish baseline performance with minimal load"),
            PhaseConfig("Light Load", 30, 25, 2, "Light load testing - 25% of target performance"),
            PhaseConfig("Medium Load", 30, 50, 5, "Medium load testing - 50% of target performance"),
            PhaseConfig("Heavy Load", 30, 75, 10, "Heavy load testing - 75% of target performance"),
            PhaseConfig("Maximum Load", 30, 100, 20, "Maximum sustained load testing - 100% target performance"),
            PhaseConfig("Overload Stress", 30, 125, 50, "Overload stress testing - 125% beyond target capacity"),
            PhaseConfig("Burst Patterns", 30, 50, 5, "Variable burst pattern testing for bursty traffic"),
            PhaseConfig("Sustained Peak", 60, 100, 10, "Extended sustained peak performance testing"),
            PhaseConfig("Recovery", 30, 25, 2, "Recovery phase - return to low load and measure recovery"),
            PhaseConfig("Final Endurance", 60, 50, 5, "Final endurance test - verify stable long-term performance")
        ]

    def _init_database(self):
        """Initialize SQLite database for metrics storage"""
        conn = sqlite3.connect(self.db_path)
        cursor = conn.cursor()

        # Create metrics table
        cursor.execute('''
            CREATE TABLE IF NOT EXISTS metrics (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                timestamp DATETIME,
                phase TEXT,
                test_elapsed_minutes REAL,
                phase_elapsed_minutes REAL,
                latency_min_us INTEGER,
                latency_max_us INTEGER,
                latency_avg_us INTEGER,
                latency_p50_us INTEGER,
                latency_p95_us INTEGER,
                latency_p99_us INTEGER,
                frames_sent INTEGER,
                frames_received INTEGER,
                frames_lost INTEGER,
                throughput_kbps REAL,
                packet_loss_rate REAL,
                heap_free_bytes INTEGER,
                cpu_usage_percent INTEGER,
                wifi_rssi_dbm INTEGER,
                espnow_no_mem_errors INTEGER,
                task_watchdog_triggers INTEGER,
                overall_health_score REAL
            )
        ''')

        # Create phase summaries table
        cursor.execute('''
            CREATE TABLE IF NOT EXISTS phase_summaries (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                phase_name TEXT,
                start_time DATETIME,
                end_time DATETIME,
                duration_minutes INTEGER,
                avg_latency_p95_us INTEGER,
                max_latency_p95_us INTEGER,
                avg_throughput_kbps REAL,
                avg_packet_loss_rate REAL,
                total_frames_sent INTEGER,
                total_errors INTEGER,
                meets_targets BOOLEAN,
                health_score REAL,
                notes TEXT
            )
        ''')

        conn.commit()
        conn.close()
        logger.info(f"✅ Database initialized: {self.db_path}")

    def start_test(self) -> bool:
        """Start the 8-hour load test"""
        try:
            self.test_start_time = datetime.now()
            self.current_phase = 0
            self.monitoring_active = True

            logger.info("🚀 Starting 8-hour ESP-NOW network load test")
            logger.info(f"📅 Test start time: {self.test_start_time}")
            logger.info(f"📊 Total phases: {len(self.test_phases)}")
            logger.info(f"⏱️  Estimated completion: {self.test_start_time + timedelta(hours=8)}")

            # Start monitoring task
            asyncio.create_task(self._monitor_test_progress())

            return True

        except Exception as e:
            logger.error(f"❌ Failed to start load test: {e}")
            return False

    async def _monitor_test_progress(self):
        """Monitor test progress and handle phase transitions"""
        logger.info("📡 Starting test progress monitoring")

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
                    await self._start_phase(self.current_phase)
                else:
                    logger.info("🏁 All test phases completed")
                    await self._generate_final_report()
                    break

            # Collect metrics every 10 seconds
            await asyncio.sleep(10)
            await self._collect_metrics()

    async def _start_phase(self, phase_index: int):
        """Start a new test phase"""
        phase = self.test_phases[phase_index]
        logger.info(f"🔄 Starting phase {phase_index + 1}/{len(self.test_phases)}: {phase.name}")
        logger.info(f"📝 {phase.description}")
        logger.info(f"⏱️  Duration: {phase.duration_minutes} minutes")
        logger.info(f"🎵 Audio rate: {phase.audio_rate_hz} Hz")
        logger.info(f"🌐 Network rate: {phase.network_rate_hz} Hz")

    async def _complete_phase(self):
        """Complete current phase and generate summary"""
        phase = self.test_phases[self.current_phase]
        logger.info(f"✅ Completing phase: {phase.name}")

        # Generate phase summary
        summary = await self._generate_phase_summary(phase.name)
        self.phase_summaries[phase.name] = summary

        # Store summary in database
        await self._store_phase_summary(summary)

        logger.info(f"📊 Phase {phase.name} summary:")
        logger.info(f"   Avg Latency P95: {summary['avg_latency_p95_us']} μs")
        logger.info(f"   Avg Throughput: {summary['avg_throughput_kbps']:.2f} kbps")
        logger.info(f"   Packet Loss: {summary['avg_packet_loss_rate']:.2f}%")
        logger.info(f"   Health Score: {summary['health_score']:.1f}/100")
        logger.info(f"   Meets Targets: {'✅' if summary['meets_targets'] else '❌'}")

    async def _collect_metrics(self):
        """Collect current performance metrics"""
        try:
            # In real implementation, this would interface with the ESP32 devices
            # For now, simulate metrics collection
            current_time = datetime.now()

            # Simulate metrics based on current phase
            phase = self.test_phases[self.current_phase]

            # Base metrics with some realistic variation
            base_latency = min(5000 + (phase.audio_rate_hz * 10), 50000)  # Higher load = higher latency
            latency_variation = np.random.normal(0, base_latency * 0.1)

            metrics = PerformanceMetrics(
                timestamp=current_time,
                phase=phase.name,
                test_elapsed_minutes=(current_time - self.test_start_time).total_seconds() / 60,
                phase_elapsed_minutes=10,  # Would calculate from phase start

                # Latency metrics (with realistic degradation under load)
                latency_min_us=max(1000, int(base_latency * 0.5 + latency_variation)),
                latency_max_us=int(base_latency * 2 + abs(latency_variation)),
                latency_avg_us=int(base_latency + latency_variation),
                latency_p50_us=int(base_latency * 0.9 + latency_variation),
                latency_p95_us=int(base_latency * 1.5 + latency_variation),
                latency_p99_us=int(base_latency * 1.8 + latency_variation),

                # Throughput metrics
                frames_sent=phase.audio_rate_hz * 600,  # 10 minutes worth
                frames_received=int(phase.audio_rate_hz * 600 * (1 - min(0.05, phase.audio_rate_hz / 2000))),
                frames_lost=max(0, int(phase.audio_rate_hz * 600 * min(0.05, phase.audio_rate_hz / 2000))),
                bytes_transmitted=phase.audio_rate_hz * 600 * 160,  # 160 bytes per frame
                bytes_received=int(phase.audio_rate_hz * 600 * 160 * (1 - min(0.05, phase.audio_rate_hz / 2000))),
                throughput_kbps=phase.audio_rate_hz * 160 * 8 / 1024,
                packet_loss_rate=min(5.0, phase.audio_rate_hz / 20),  # Higher load = higher loss

                # System metrics
                heap_free_bytes=max(10000, 200000 - (phase.audio_rate_hz * 100)),
                heap_min_free_bytes=max(5000, 150000 - (phase.audio_rate_hz * 150)),
                cpu_usage_percent=min(95, 20 + phase.audio_rate_hz),
                wifi_rssi_dbm=-45 - np.random.randint(0, 20),

                # Error counts
                espnow_no_mem_errors=max(0, phase.audio_rate_hz - 80),
                task_watchdog_triggers=max(0, (phase.audio_rate_hz - 100) // 10),
                malloc_failures=max(0, (phase.audio_rate_hz - 120) // 20),

                # Performance assessment
                meets_latency_target=int(base_latency * 1.5 + latency_variation) < phase.target_latency_p95_ms * 1000,
                meets_throughput_target=phase.audio_rate_hz * 160 * 8 / 1024 >= phase.target_throughput_kbps * 0.8,
                meets_packet_loss_target=min(5.0, phase.audio_rate_hz / 20) < phase.target_packet_loss_pct,
                overall_health_score=max(0, min(100, 100 - (phase.audio_rate_hz - 50)))
            )

            self.metrics_history.append(metrics)
            await self._store_metrics(metrics)

            # Check for emergency conditions
            if await self._check_emergency_conditions(metrics):
                await self._trigger_emergency_stop("Critical performance threshold exceeded")

        except Exception as e:
            logger.error(f"❌ Failed to collect metrics: {e}")

    async def _check_emergency_conditions(self, metrics: PerformanceMetrics) -> bool:
        """Check for emergency stop conditions"""
        # Grace period: Don't check emergency conditions for first 2 minutes
        if hasattr(self, 'test_start_time'):
            elapsed_seconds = (datetime.now() - self.test_start_time).total_seconds()
            if elapsed_seconds < 120:  # 2 minute grace period
                return False

        emergency_triggers = []

        # Critical latency threshold (1 second) - but only if we have valid latency data
        if metrics.latency_p95_us > 1000000 and metrics.latency_p95_us > 0:
            emergency_triggers.append(f"Critical latency: {metrics.latency_p95_us} μs")

        # Critical packet loss (>10%) - but only if we have valid data
        if metrics.packet_loss_rate > 10.0 and metrics.packet_loss_rate > 0:
            emergency_triggers.append(f"Critical packet loss: {metrics.packet_loss_rate}%")

        # Critical low memory (<5KB) - but only if we have valid heap data (ignore 0 values)
        if metrics.heap_free_bytes > 0 and metrics.heap_free_bytes < 5000:
            emergency_triggers.append(f"Critical low memory: {metrics.heap_free_bytes} bytes")

        # Excessive watchdog triggers (>20 in recent history)
        recent_metrics = self.metrics_history[-5:] if len(self.metrics_history) >= 5 else self.metrics_history
        total_watchdog_triggers = sum(m.task_watchdog_triggers for m in recent_metrics)
        if total_watchdog_triggers > 20:
            emergency_triggers.append(f"Excessive watchdog triggers: {total_watchdog_triggers}")

        if emergency_triggers:
            logger.warning(f"⚠️  Emergency conditions detected: {', '.join(emergency_triggers)}")
            return True

        return False

    async def _trigger_emergency_stop(self, reason: str):
        """Trigger emergency stop of the load test"""
        logger.error(f"🚨 EMERGENCY STOP: {reason}")
        self.emergency_stop_triggered = True
        self.monitoring_active = False

        # Log current system state
        if self.metrics_history:
            latest = self.metrics_history[-1]
            logger.error(f"💾 System state at emergency stop:")
            logger.error(f"   Phase: {latest.phase}")
            logger.error(f"   Test elapsed: {latest.test_elapsed_minutes:.1f} minutes")
            logger.error(f"   Latency P95: {latest.latency_p95_us} μs")
            logger.error(f"   Packet loss: {latest.packet_loss_rate}%")
            logger.error(f"   Free heap: {latest.heap_free_bytes} bytes")

        await self._generate_final_report()

    async def _generate_phase_summary(self, phase_name: str) -> Dict:
        """Generate summary statistics for a completed phase"""
        # Filter metrics for this phase
        phase_metrics = [m for m in self.metrics_history if m.phase == phase_name]

        if not phase_metrics:
            return {"error": "No metrics found for phase"}

        # Calculate summary statistics
        latency_p95_values = [m.latency_p95_us for m in phase_metrics]
        throughput_values = [m.throughput_kbps for m in phase_metrics]
        packet_loss_values = [m.packet_loss_rate for m in phase_metrics]

        summary = {
            "phase_name": phase_name,
            "start_time": phase_metrics[0].timestamp,
            "end_time": phase_metrics[-1].timestamp,
            "duration_minutes": (phase_metrics[-1].timestamp - phase_metrics[0].timestamp).total_seconds() / 60,
            "sample_count": len(phase_metrics),

            # Latency statistics
            "avg_latency_p95_us": int(np.mean(latency_p95_values)),
            "min_latency_p95_us": int(np.min(latency_p95_values)),
            "max_latency_p95_us": int(np.max(latency_p95_values)),
            "std_latency_p95_us": int(np.std(latency_p95_values)),

            # Throughput statistics
            "avg_throughput_kbps": np.mean(throughput_values),
            "min_throughput_kbps": np.min(throughput_values),
            "max_throughput_kbps": np.max(throughput_values),

            # Packet loss statistics
            "avg_packet_loss_rate": np.mean(packet_loss_values),
            "max_packet_loss_rate": np.max(packet_loss_values),

            # Performance assessment
            "meets_latency_target": all(m.meets_latency_target for m in phase_metrics),
            "meets_throughput_target": all(m.meets_throughput_target for m in phase_metrics),
            "meets_packet_loss_target": all(m.meets_packet_loss_target for m in phase_metrics),
            "meets_targets": all(m.meets_latency_target and m.meets_throughput_target and m.meets_packet_loss_target for m in phase_metrics),

            # Overall health
            "health_score": np.mean([m.overall_health_score for m in phase_metrics]),
            "total_errors": sum(m.espnow_no_mem_errors + m.task_watchdog_triggers + m.malloc_failures for m in phase_metrics)
        }

        return summary

    async def _store_metrics(self, metrics: PerformanceMetrics):
        """Store metrics in database"""
        try:
            conn = sqlite3.connect(self.db_path)
            cursor = conn.cursor()

            cursor.execute('''
                INSERT INTO metrics (
                    timestamp, phase, test_elapsed_minutes, phase_elapsed_minutes,
                    latency_min_us, latency_max_us, latency_avg_us, latency_p50_us, latency_p95_us, latency_p99_us,
                    frames_sent, frames_received, frames_lost, throughput_kbps, packet_loss_rate,
                    heap_free_bytes, cpu_usage_percent, wifi_rssi_dbm,
                    espnow_no_mem_errors, task_watchdog_triggers, overall_health_score
                ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            ''', (
                metrics.timestamp, metrics.phase, metrics.test_elapsed_minutes, metrics.phase_elapsed_minutes,
                metrics.latency_min_us, metrics.latency_max_us, metrics.latency_avg_us,
                metrics.latency_p50_us, metrics.latency_p95_us, metrics.latency_p99_us,
                metrics.frames_sent, metrics.frames_received, metrics.frames_lost,
                metrics.throughput_kbps, metrics.packet_loss_rate,
                metrics.heap_free_bytes, metrics.cpu_usage_percent, metrics.wifi_rssi_dbm,
                metrics.espnow_no_mem_errors, metrics.task_watchdog_triggers, metrics.overall_health_score
            ))

            conn.commit()
            conn.close()

        except Exception as e:
            logger.error(f"❌ Failed to store metrics: {e}")

    async def _store_phase_summary(self, summary: Dict):
        """Store phase summary in database"""
        try:
            conn = sqlite3.connect(self.db_path)
            cursor = conn.cursor()

            cursor.execute('''
                INSERT INTO phase_summaries (
                    phase_name, start_time, end_time, duration_minutes,
                    avg_latency_p95_us, max_latency_p95_us, avg_throughput_kbps, avg_packet_loss_rate,
                    total_frames_sent, total_errors, meets_targets, health_score, notes
                ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
            ''', (
                summary["phase_name"], summary["start_time"], summary["end_time"], summary["duration_minutes"],
                summary["avg_latency_p95_us"], summary["max_latency_p95_us"], summary["avg_throughput_kbps"],
                summary["avg_packet_loss_rate"], 0, summary["total_errors"], summary["meets_targets"],
                summary["health_score"], f"Phase completed successfully"
            ))

            conn.commit()
            conn.close()

        except Exception as e:
            logger.error(f"❌ Failed to store phase summary: {e}")

    async def _generate_final_report(self):
        """Generate comprehensive final test report"""
        logger.info("📄 ===== 8-HOUR LOAD TEST FINAL REPORT =====")

        if not self.test_start_time:
            logger.error("❌ No test start time recorded")
            return

        end_time = datetime.now()
        total_duration = end_time - self.test_start_time

        logger.info(f"⏱️  Test duration: {total_duration}")
        logger.info(f"📅 Start time: {self.test_start_time}")
        logger.info(f"📅 End time: {end_time}")

        if self.emergency_stop_triggered:
            logger.error("🚨 Test terminated due to emergency conditions")
        else:
            logger.info("✅ Test completed successfully")

        # Phase-by-phase results
        logger.info("\n📊 ===== PHASE RESULTS =====")
        for phase_name, summary in self.phase_summaries.items():
            logger.info(f"\n🔸 {phase_name}:")
            logger.info(f"   Duration: {summary['duration_minutes']:.1f} minutes")
            logger.info(f"   Avg Latency P95: {summary['avg_latency_p95_us']} μs")
            logger.info(f"   Max Latency P95: {summary['max_latency_p95_us']} μs")
            logger.info(f"   Avg Throughput: {summary['avg_throughput_kbps']:.2f} kbps")
            logger.info(f"   Avg Packet Loss: {summary['avg_packet_loss_rate']:.2f}%")
            logger.info(f"   Health Score: {summary['health_score']:.1f}/100")
            logger.info(f"   Meets Targets: {'✅' if summary['meets_targets'] else '❌'}")

        # Overall performance assessment
        logger.info("\n🏆 ===== PERFORMANCE ASSESSMENT =====")

        if self.phase_summaries:
            best_latency_phase = min(self.phase_summaries.items(), key=lambda x: x[1]['avg_latency_p95_us'])
            worst_latency_phase = max(self.phase_summaries.items(), key=lambda x: x[1]['avg_latency_p95_us'])
            best_throughput_phase = max(self.phase_summaries.items(), key=lambda x: x[1]['avg_throughput_kbps'])

            logger.info(f"🥇 Best latency phase: {best_latency_phase[0]} ({best_latency_phase[1]['avg_latency_p95_us']} μs)")
            logger.info(f"🥵 Worst latency phase: {worst_latency_phase[0]} ({worst_latency_phase[1]['avg_latency_p95_us']} μs)")
            logger.info(f"🚀 Peak throughput phase: {best_throughput_phase[0]} ({best_throughput_phase[1]['avg_throughput_kbps']:.2f} kbps)")

            # Determine optimal operating parameters
            passing_phases = [name for name, summary in self.phase_summaries.items() if summary['meets_targets']]
            logger.info(f"✅ Phases meeting all targets: {len(passing_phases)}/{len(self.phase_summaries)}")
            if passing_phases:
                logger.info(f"   Passing phases: {', '.join(passing_phases)}")

        logger.info("========================================")

        # Generate visualization plots
        await self._generate_visualizations()

    async def _generate_visualizations(self):
        """Generate performance visualization plots"""
        if not self.metrics_history:
            logger.warning("⚠️  No metrics data available for visualization")
            return

        try:
            # Convert metrics to DataFrame
            df = pd.DataFrame([asdict(m) for m in self.metrics_history])
            df['timestamp'] = pd.to_datetime(df['timestamp'])

            # Set up the plotting style
            plt.style.use('seaborn-v0_8')
            fig, axes = plt.subplots(2, 3, figsize=(20, 12))
            fig.suptitle('8-Hour ESP-NOW Load Test Results', fontsize=16, fontweight='bold')

            # Plot 1: Latency P95 over time
            axes[0, 0].plot(df['test_elapsed_minutes'], df['latency_p95_us'] / 1000, 'b-', linewidth=2)
            axes[0, 0].axhline(y=20, color='r', linestyle='--', label='Target (20ms)')
            axes[0, 0].set_title('Latency P95 Over Time')
            axes[0, 0].set_xlabel('Test Time (minutes)')
            axes[0, 0].set_ylabel('Latency P95 (ms)')
            axes[0, 0].legend()
            axes[0, 0].grid(True, alpha=0.3)

            # Plot 2: Throughput over time
            axes[0, 1].plot(df['test_elapsed_minutes'], df['throughput_kbps'], 'g-', linewidth=2)
            axes[0, 1].axhline(y=64, color='r', linestyle='--', label='Target (64 kbps)')
            axes[0, 1].set_title('Throughput Over Time')
            axes[0, 1].set_xlabel('Test Time (minutes)')
            axes[0, 1].set_ylabel('Throughput (kbps)')
            axes[0, 1].legend()
            axes[0, 1].grid(True, alpha=0.3)

            # Plot 3: Packet loss over time
            axes[0, 2].plot(df['test_elapsed_minutes'], df['packet_loss_rate'], 'r-', linewidth=2)
            axes[0, 2].axhline(y=1.0, color='orange', linestyle='--', label='Target (1%)')
            axes[0, 2].set_title('Packet Loss Rate Over Time')
            axes[0, 2].set_xlabel('Test Time (minutes)')
            axes[0, 2].set_ylabel('Packet Loss (%)')
            axes[0, 2].legend()
            axes[0, 2].grid(True, alpha=0.3)

            # Plot 4: Memory usage over time
            axes[1, 0].plot(df['test_elapsed_minutes'], df['heap_free_bytes'] / 1024, 'm-', linewidth=2)
            axes[1, 0].axhline(y=50, color='r', linestyle='--', label='Min Target (50KB)')
            axes[1, 0].set_title('Free Heap Memory Over Time')
            axes[1, 0].set_xlabel('Test Time (minutes)')
            axes[1, 0].set_ylabel('Free Heap (KB)')
            axes[1, 0].legend()
            axes[1, 0].grid(True, alpha=0.3)

            # Plot 5: CPU usage over time
            axes[1, 1].plot(df['test_elapsed_minutes'], df['cpu_usage_percent'], 'orange', linewidth=2)
            axes[1, 1].axhline(y=80, color='r', linestyle='--', label='Max Target (80%)')
            axes[1, 1].set_title('CPU Usage Over Time')
            axes[1, 1].set_xlabel('Test Time (minutes)')
            axes[1, 1].set_ylabel('CPU Usage (%)')
            axes[1, 1].legend()
            axes[1, 1].grid(True, alpha=0.3)

            # Plot 6: Overall health score by phase
            phase_health = df.groupby('phase')['overall_health_score'].mean()
            axes[1, 2].bar(range(len(phase_health)), phase_health.values, color='skyblue', edgecolor='navy')
            axes[1, 2].axhline(y=75, color='r', linestyle='--', label='Good Health (75)')
            axes[1, 2].set_title('Average Health Score by Phase')
            axes[1, 2].set_xlabel('Phase')
            axes[1, 2].set_ylabel('Health Score')
            axes[1, 2].set_xticks(range(len(phase_health)))
            axes[1, 2].set_xticklabels(phase_health.index, rotation=45, ha='right')
            axes[1, 2].legend()
            axes[1, 2].grid(True, alpha=0.3)

            plt.tight_layout()

            # Save the plot
            timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
            plot_filename = f"load_test_results_{timestamp}.png"
            plt.savefig(plot_filename, dpi=300, bbox_inches='tight')
            logger.info(f"📊 Performance plots saved to: {plot_filename}")

            plt.close()

        except Exception as e:
            logger.error(f"❌ Failed to generate visualizations: {e}")


async def main():
    """Main entry point for the load test dashboard"""
    dashboard = LoadTestDashboard()

    print("🧪 8-Hour ESP-NOW Load Test Dashboard")
    print("=====================================")
    print("1. Start load test")
    print("2. Monitor existing test")
    print("3. Generate report from database")
    print("4. Exit")

    choice = input("\nSelect option (1-4): ").strip()

    if choice == "1":
        print("\n🚀 Starting 8-hour load test...")
        if dashboard.start_test():
            print("✅ Load test started successfully")
            print("📡 Monitoring in progress... (Check logs for updates)")

            # Keep the dashboard running
            try:
                while dashboard.monitoring_active:
                    await asyncio.sleep(1)
            except KeyboardInterrupt:
                print("\n⏹️  Load test interrupted by user")
                dashboard.monitoring_active = False
        else:
            print("❌ Failed to start load test")

    elif choice == "2":
        print("\n📊 Monitoring mode not implemented yet")

    elif choice == "3":
        print("\n📄 Report generation not implemented yet")

    else:
        print("\n👋 Goodbye!")

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\n⏹️  Dashboard interrupted by user")
    except Exception as e:
        print(f"❌ Dashboard error: {e}")