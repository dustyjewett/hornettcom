# 8-Hour ESP-NOW Network Load Test Framework

## Overview

This comprehensive load testing framework is designed to determine the optimal performance characteristics of the ESP-NOW network for real-time audio streaming over an 8-hour continuous test period. The framework systematically evaluates network performance under various load conditions to identify the best-case performance envelope.

## Test Framework Architecture

### 🎯 **Objectives**
- Determine maximum sustainable throughput without quality degradation
- Identify optimal latency performance under various network loads
- Measure system stability and reliability over extended periods
- Establish performance baselines and operational limits
- Generate comprehensive performance profiles for optimization

### 📊 **Test Phases (10 Phases, 8 Hours Total)**

| Phase | Name | Duration | Audio Rate | Network Load | Description |
|-------|------|----------|------------|--------------|-------------|
| 1 | Baseline | 30 min | 10 Hz | Minimal | Establish baseline performance |
| 2 | Light Load | 30 min | 25 Hz | Light | 25% target load testing |
| 3 | Medium Load | 30 min | 50 Hz | Medium | 50% target load testing |
| 4 | Heavy Load | 30 min | 75 Hz | Heavy | 75% target load testing |
| 5 | Maximum Load | 30 min | 100 Hz | High | 100% target performance |
| 6 | Overload Stress | 30 min | 125 Hz | Extreme | 125% beyond capacity |
| 7 | Burst Patterns | 30 min | 50 Hz | Bursty | Variable burst traffic |
| 8 | Sustained Peak | 60 min | 100 Hz | High | Extended peak performance |
| 9 | Recovery | 30 min | 25 Hz | Light | Recovery measurement |
| 10 | Final Endurance | 60 min | 50 Hz | Medium | Long-term stability |

### 🔍 **Key Performance Indicators (KPIs)**

#### Primary Metrics
- **Latency P95**: Target <20ms (emergency stop >1000ms)
- **Packet Loss**: Target <1% (emergency stop >10%)
- **Throughput**: Target 64+ kbps sustained
- **Memory Usage**: Minimum 50KB free heap
- **CPU Usage**: Maximum 80% utilization

#### System Health Metrics
- Task watchdog triggers
- Memory allocation failures
- ESP-NOW buffer errors
- WiFi signal quality (RSSI)
- System stability indicators

### 🏗️ **Implementation Components**

#### 1. Load Test Configuration (`load_test_config.h`)
- Comprehensive phase definitions with precise timing
- Performance thresholds and emergency stop conditions
- Audio, network, and system load parameters
- Metrics collection intervals and storage formats

#### 2. Test Orchestrator (`load_test_orchestrator.c`)
- Multi-task architecture with dedicated cores
- Real-time metrics collection (1Hz sampling)
- Automated phase transitions with summaries
- Emergency stop conditions and safety mechanisms
- Comprehensive final report generation

#### 3. Dashboard and Analysis (`load_test_dashboard.py`)
- Real-time monitoring and visualization
- SQLite database for metrics storage
- Automated report generation with plots
- Performance trend analysis
- Phase-by-phase comparison tools

## 🚀 **Running the Load Test**

### Prerequisites
```bash
# ESP32 firmware with load test framework
# Python dashboard dependencies
pip install pandas matplotlib seaborn asyncio sqlite3
```

### Starting the Test
```bash
# 1. Flash ESP32 devices with load test firmware
# 2. Start the dashboard
python load_test_dashboard.py

# 3. Select option 1 to start 8-hour test
# 4. Monitor progress in real-time logs
# 5. Review comprehensive final report
```

### Test Execution Flow
1. **Initialization**: All devices reset and baseline metrics collected
2. **Phase Execution**: Sequential execution of 10 test phases
3. **Real-time Monitoring**: Continuous metrics collection and analysis
4. **Emergency Handling**: Automatic stop if critical thresholds exceeded
5. **Final Analysis**: Comprehensive performance report with visualizations

## 📈 **Expected Outputs**

### Real-time Metrics (Every Second)
```
📈 Phase: Heavy Load | Latency P95: 12543 μs | Loss: 0.25% | Heap: 124 KB | CPU: 67% | RSSI: -52 dBm
```

### Phase Summary Reports
```
📋 ===== PHASE SUMMARY: Heavy Load =====
⏱️  Duration: 30 minutes
🎯 Latency - Min: 2100 μs, Avg: 8450 μs, P95: 15200 μs, Max: 28100 μs
📊 Throughput: 48.2 kbps, Packet Loss: 0.32%
💾 Memory - Free: 118 KB, Min Free: 95 KB
⚡ CPU Usage: 71%, WiFi RSSI: -54 dBm
❌ Errors - NO_MEM: 12, Watchdog: 0, Malloc Fails: 0
✅ Phase Heavy Load meets performance KPIs
```

### Final Comprehensive Report
- **Performance Assessment**: Best/worst performing phases
- **Optimal Operating Parameters**: Identified sweet spots
- **Stability Analysis**: Long-term performance trends
- **Resource Utilization**: Memory, CPU, network efficiency
- **Error Analysis**: Failure modes and recovery patterns

### Visualization Outputs
- Latency trends over 8-hour period
- Throughput performance by phase
- Packet loss patterns and spikes
- Memory usage and system health
- Performance correlation analysis

## 🎯 **Performance Analysis Goals**

### Primary Questions to Answer
1. **What is the maximum sustainable audio frame rate with <20ms latency?**
2. **How does performance degrade under increasing network load?**
3. **What are the optimal operating parameters for real-time audio?**
4. **How stable is performance over extended 8-hour periods?**
5. **What are the failure modes and recovery characteristics?**

### Performance Envelope Mapping
- **Green Zone**: Optimal performance with all KPIs met
- **Yellow Zone**: Acceptable performance with some degradation
- **Red Zone**: Performance below requirements
- **Failure Zone**: System instability or emergency conditions

### Optimization Insights
- Identify bottlenecks and resource constraints
- Determine optimal buffer sizes and timing parameters
- Establish monitoring thresholds for production systems
- Create performance baselines for regression testing

## ⚠️ **Safety and Emergency Features**

### Emergency Stop Conditions
- Latency P95 > 1000ms (1 second)
- Packet loss > 10%
- Free heap < 5KB
- Excessive watchdog triggers (>20 in 5 minutes)

### System Protection
- Automatic test termination on critical conditions
- Comprehensive state logging at emergency stop
- Safe device recovery and reset procedures
- Data preservation during unexpected shutdowns

## 📊 **Data Collection and Storage**

### Metrics Database Schema
- **Real-time metrics**: 1-second interval samples
- **Phase summaries**: Aggregated statistics per phase
- **System events**: Errors, warnings, and state changes
- **Performance correlations**: Multi-dimensional analysis

### Export Formats
- SQLite database for programmatic access
- CSV exports for spreadsheet analysis
- PNG/PDF plots for presentations
- JSON reports for integration with other tools

## 🔄 **Iterative Testing and Optimization**

### Test Cycles
1. **Baseline Run**: Establish current performance profile
2. **Optimization Run**: Test improvements and configurations
3. **Regression Run**: Verify no performance degradation
4. **Stress Run**: Push system beyond normal operating limits

### Continuous Improvement
- Use results to guide ESP-NOW configuration tuning
- Identify optimal WiFi channel and power settings
- Optimize buffer sizes and timing parameters
- Establish production monitoring thresholds

This framework provides the foundation for scientifically determining the best-case performance characteristics of the ESP-NOW network for real-time audio applications, enabling data-driven optimization and reliable production deployment.