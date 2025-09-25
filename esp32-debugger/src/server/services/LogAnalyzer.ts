import { FileManager } from './FileManager';
import { LogEntry, AnalysisResult, DeviceIssue } from '../types';

export class LogAnalyzer {
  private fileManager = new FileManager();

  async analyzeCapture(captureId: string): Promise<AnalysisResult> {
    // Refresh captures to ensure we have the latest files loaded
    this.fileManager.refreshCaptures();

    const capture = this.fileManager.getCapture(captureId);
    if (!capture) {
      throw new Error('Capture not found');
    }

    const logEntries = this.fileManager.getCaptureLogEntries(captureId);
    const errorEntries = this.extractErrorEntries(logEntries);
    const issues = this.detectIssues(logEntries);

    const analysis: AnalysisResult = {
      captureId,
      totalEntries: logEntries.length,
      timespan: this.calculateTimespan(logEntries),
      devices: this.analyzeDevices(logEntries),
      issues,
      errorEntries,
      networkStatus: this.analyzeNetworkStatus(logEntries),
      meshHealth: this.analyzeMeshHealth(logEntries, issues),
      latencyAnalysis: this.analyzeLatency(logEntries),
      // Iteration 2: Enhanced Error Handling & Recovery Analysis
      circuitBreakerAnalysis: this.analyzeCircuitBreaker(logEntries),
      messagePriorityAnalysis: this.analyzeMessagePriority(logEntries),
      peerHealthAnalysis: this.analyzePeerHealth(logEntries),
      summary: ''
    };

    analysis.summary = this.generateSummary(analysis);

    return analysis;
  }

  private calculateTimespan(logEntries: LogEntry[]): { start: Date; end: Date; duration: number } {
    if (logEntries.length === 0) {
      const now = new Date();
      return { start: now, end: now, duration: 0 };
    }

    const start = new Date(logEntries[0].timestamp);
    const end = new Date(logEntries[logEntries.length - 1].timestamp);
    const duration = end.getTime() - start.getTime();

    return { start, end, duration };
  }

  private analyzeDevices(logEntries: LogEntry[]) {
    const deviceStats = new Map<string, any>();

    // Phase 5: Enhanced device type recognition for 5-device network
    const getDeviceDisplayName = (deviceName: string) => {
      if (deviceName.includes('ESP32S3-TFT-Feather')) return 'ESP32-S3 TFT Feather';
      if (deviceName.includes('ESP32S3-Zero')) return 'ESP32-S3 Zero';
      if (deviceName.includes('ESP32S3-128')) return 'ESP32-S3 1.28" LCD';
      if (deviceName.includes('Waveshare-S3-Mini')) return 'Waveshare ESP32-S3 Mini';
      if (deviceName.includes('ESP32C3-2424S012')) return 'ESP32-C3 2424S012';
      return deviceName; // Fallback to original name
    };

    for (const entry of logEntries) {
      if (!deviceStats.has(entry.device)) {
        deviceStats.set(entry.device, {
          name: entry.device,
          displayName: getDeviceDisplayName(entry.device),
          totalLogs: 0,
          errors: 0,
          reboots: 0,
          lastSeen: entry.timestamp,
          messagesSent: 0,
          messagesReceived: 0,
          role: 'unknown',
          connected: false,
          layer: 0
        });
      }

      const stats = deviceStats.get(entry.device);
      stats.totalLogs++;
      stats.lastSeen = entry.timestamp;

      // Analyze log content for actual errors (not normal diagnostic messages)
      if (entry.level === 'E' ||
          (entry.message.includes('ERROR') && !entry.message.includes('[FAIL][1]root:')) ||
          (entry.message.includes('FAIL') && !entry.message.includes('[FAIL][1]root:')) ||
          entry.message.includes('ESP_ERR_') ||
          entry.message.includes('abort()') ||
          entry.message.includes('Panic') ||
          entry.message.includes('LoadProhibited') ||
          entry.message.includes('StoreProhibited') ||
          entry.message.includes('InstrFetchProhibited')) {
        // Exclude normal mesh diagnostic messages
        if (!entry.message.includes('mesh: [FAIL][1]root:')) {
          stats.errors++;
        }
      }

      if (entry.message.includes('rst:') || entry.message.includes('boot:')) {
        stats.reboots++;
      }

      // Parse structured JSON logs (prioritize over text parsing)
      try {
        // Check if the message is JSON structured data
        if (entry.message.startsWith('{') && entry.message.endsWith('}')) {
          const jsonData = JSON.parse(entry.message);

          // Handle structured metrics logs
          if (jsonData.type === 'metrics') {
            stats.messagesSent = Math.max(stats.messagesSent, jsonData.frames_sent || 0);
            stats.messagesReceived = Math.max(stats.messagesReceived, jsonData.frames_received || 0);

            // Extract role from structured JSON (highest priority)
            if (jsonData.role && jsonData.role !== 'unknown') {
              stats.role = jsonData.role.toLowerCase() as 'host' | 'client';
            }
          }

          // Handle system summary events (Single Event Logging)
          if (jsonData.type === 'system_summary') {
            // Extract comprehensive system state
            const audioMetrics = jsonData.audio_metrics || {};
            const systemHealth = jsonData.system_health || {};
            const networkStatus = jsonData.network_status || {};

            stats.messagesSent = Math.max(stats.messagesSent, audioMetrics.frames_sent || 0);
            stats.messagesReceived = Math.max(stats.messagesReceived, audioMetrics.frames_received || 0);

            // IGNORE firmware role claims - infer from actual behavior
            // Host receives much more than it sends (listening to multiple clients)
            // Client sends much more than it receives (talking to host)
            const sent = audioMetrics.frames_sent || stats.messagesSent || 0;
            const received = audioMetrics.frames_received || stats.messagesReceived || 0;

            if (sent > 0 || received > 0) {
              if (received > sent * 2) {
                // Receiving significantly more than sending = HOST
                stats.role = 'host';
              } else if (sent > received * 2) {
                // Sending significantly more than receiving = CLIENT
                stats.role = 'client';
              }
              // If ratio is close, leave role as determined by other methods
            }

            // Could extract additional metrics:
            // - systemHealth.heap_free_bytes
            // - networkStatus.peers_connected
            // - networkStatus.circuit_breaker_active
          }
        }
      } catch (e) {
        // Not valid JSON, continue to text parsing
      }

      // Extract network statistics (ESP-NOW Iteration 2 formats) - FALLBACK for legacy logs
      // Pattern: "📊 Audio Stats: Sent: X, Received: Y" (ESP-NOW sender stats)
      // Pattern: "📊 Recv Stats: Sent: X, Received: Y" (Audio integration receiver stats)
      const espnowStatsMatch = entry.message.match(/📊 (?:Audio |Recv )?Stats: Sent: (\d+), Received: (\d+)/);
      if (espnowStatsMatch) {
        const sent = parseInt(espnowStatsMatch[1]);
        const received = parseInt(espnowStatsMatch[2]);

        // Take the highest values seen (stats should be monotonically increasing)
        stats.messagesSent = Math.max(stats.messagesSent, sent);
        stats.messagesReceived = Math.max(stats.messagesReceived, received);
      }

      // Legacy ESP-MESH format (for backward compatibility)
      const sentMatch = entry.message.match(/Sent:\s*(\d+)/);
      if (sentMatch) {
        stats.messagesSent = parseInt(sentMatch[1]);
      }

      const receivedMatch = entry.message.match(/Received:\s*(\d+)/);
      if (receivedMatch) {
        stats.messagesReceived = parseInt(receivedMatch[1]);
      }

      // IGNORE firmware role claims from text logs - behavior-based role detection handled elsewhere
      // The firmware role assignment logic is unreliable when devices join at different times

      // Legacy ESP-MESH role detection (for backward compatibility)
      if (entry.message.includes('Root=YES')) {
        stats.role = 'root';
      } else if (entry.message.includes('Root=NO')) {
        stats.role = 'child';
      }

      // ESP-NOW connection status (inferred from successful message exchange)
      if (entry.message.includes('📥 Received') ||
          entry.message.includes('📤 Sent') ||
          entry.message.includes('📥 STRESS_TEST_RECV') ||
          entry.message.includes('AUDIO_FRAME')) {
        stats.connected = true;
      }

      // Legacy ESP-MESH connection status (for backward compatibility)
      if (entry.message.includes('Connected=YES')) {
        stats.connected = true;
      } else if (entry.message.includes('Connected=NO')) {
        stats.connected = false;
      }

      // Extract layer
      const layerMatch = entry.message.match(/Layer=(\d+)/);
      if (layerMatch) {
        stats.layer = parseInt(layerMatch[1]);
      }
    }

    // Apply behavior-based role detection for all devices
    // This overrides any firmware role claims since firmware role assignment is unreliable
    for (const stats of deviceStats.values()) {
      if (stats.messagesSent > 0 || stats.messagesReceived > 0) {
        if (stats.messagesReceived > stats.messagesSent * 2) {
          // Receiving significantly more than sending = HOST (listening to multiple clients)
          stats.role = 'host';
        } else if (stats.messagesSent > stats.messagesReceived * 2) {
          // Sending significantly more than receiving = CLIENT (talking to host)
          stats.role = 'client';
        }
        // If send/receive ratio is close (within 2x), leave as unknown - indicates a problem
      }
    }

    const devicesArray = Array.from(deviceStats.values());

    // Sort devices with host first, then by message activity
    return devicesArray.sort((a, b) => {
      // Host devices first
      if (a.role === 'host' && b.role !== 'host') return -1;
      if (b.role === 'host' && a.role !== 'host') return 1;

      // Then by total message activity (sent + received)
      const activityA = a.messagesSent + a.messagesReceived;
      const activityB = b.messagesSent + b.messagesReceived;
      return activityB - activityA;
    });
  }

  private detectIssues(logEntries: LogEntry[]): DeviceIssue[] {
    const issues: DeviceIssue[] = [];

    // Group by device for analysis
    const deviceLogs = new Map<string, LogEntry[]>();
    for (const entry of logEntries) {
      if (!deviceLogs.has(entry.device)) {
        deviceLogs.set(entry.device, []);
      }
      deviceLogs.get(entry.device)!.push(entry);
    }

    for (const [deviceName, logs] of deviceLogs) {
      // Check for frequent reboots
      const reboots = logs.filter(log =>
        log.message.includes('rst:') ||
        log.message.includes('boot:') ||
        log.message.includes('ESP-ROM')
      );

      if (reboots.length > 2) {
        issues.push({
          device: deviceName,
          type: 'frequent_reboots',
          severity: 'high',
          description: `Device rebooted ${reboots.length} times`,
          firstOccurrence: reboots[0].timestamp,
          lastOccurrence: reboots[reboots.length - 1].timestamp,
          count: reboots.length
        });
      }

      // Check for stack overflows
      const stackOverflows = logs.filter(log =>
        log.message.includes('stack overflow') ||
        log.message.includes('CORRUPTED')
      );

      if (stackOverflows.length > 0) {
        issues.push({
          device: deviceName,
          type: 'stack_overflow',
          severity: 'critical',
          description: `Stack overflow detected`,
          firstOccurrence: stackOverflows[0].timestamp,
          lastOccurrence: stackOverflows[stackOverflows.length - 1].timestamp,
          count: stackOverflows.length
        });
      }

      // Check for mesh connection issues
      const connectionIssues = logs.filter(log =>
        log.message.includes('Failed to connect') ||
        log.message.includes('Connection timeout') ||
        log.message.includes('Parent disconnected')
      );

      if (connectionIssues.length > 5) {
        issues.push({
          device: deviceName,
          type: 'connection_issues',
          severity: 'medium',
          description: `Frequent connection issues`,
          firstOccurrence: connectionIssues[0].timestamp,
          lastOccurrence: connectionIssues[connectionIssues.length - 1].timestamp,
          count: connectionIssues.length
        });
      }

      // Check for message delivery failures (ESP-MESH)
      const messageFailures = logs.filter(log =>
        log.message.includes('Message send failed') ||
        log.message.includes('ESP_ERR_MESH_NO_ROUTE')
      );

      if (messageFailures.length > 0) {
        issues.push({
          device: deviceName,
          type: 'message_failures',
          severity: 'medium',
          description: `Message delivery failures`,
          firstOccurrence: messageFailures[0].timestamp,
          lastOccurrence: messageFailures[messageFailures.length - 1].timestamp,
          count: messageFailures.length
        });
      }

      // Check for ESP-NOW specific issues
      const espnowMemoryIssues = logs.filter(log =>
        log.message.includes('ESP_ERR_ESPNOW_NO_MEM') ||
        log.message.includes('ESP-NOW out of memory')
      );

      if (espnowMemoryIssues.length > 5) {
        issues.push({
          device: deviceName,
          type: 'espnow_memory',
          severity: 'medium',
          description: `ESP-NOW memory exhaustion issues`,
          firstOccurrence: espnowMemoryIssues[0].timestamp,
          lastOccurrence: espnowMemoryIssues[espnowMemoryIssues.length - 1].timestamp,
          count: espnowMemoryIssues.length
        });
      }

      // Check for ESP-NOW send failures
      const espnowSendFailures = logs.filter(log =>
        log.message.includes('Failed to send PING') ||
        log.message.includes('Failed to send PONG') ||
        log.message.includes('Failed to send audio data')
      );

      if (espnowSendFailures.length > 0) {
        issues.push({
          device: deviceName,
          type: 'espnow_send_failures',
          severity: 'medium',
          description: `ESP-NOW transmission failures`,
          firstOccurrence: espnowSendFailures[0].timestamp,
          lastOccurrence: espnowSendFailures[espnowSendFailures.length - 1].timestamp,
          count: espnowSendFailures.length
        });
      }

      // Check for RMT channel issues (LED interference)
      const rmtIssues = logs.filter(log =>
        log.message.includes('rmt_tx_enable') ||
        log.message.includes('led_strip_rmt_refresh')
      );

      if (rmtIssues.length > 0) {
        issues.push({
          device: deviceName,
          type: 'rmt_interference',
          severity: 'low',
          description: `RMT channel interference with LED control`,
          firstOccurrence: rmtIssues[0].timestamp,
          lastOccurrence: rmtIssues[rmtIssues.length - 1].timestamp,
          count: rmtIssues.length
        });
      }
    }

    // Detect ping/pong communication stagnation
    this.detectCommunicationStagnation(logEntries, issues);

    // Detect latency issues
    this.detectLatencyIssues(logEntries, issues);

    return issues.sort((a, b) => {
      const severityOrder = { critical: 3, high: 2, medium: 1, low: 0 };
      return severityOrder[b.severity] - severityOrder[a.severity];
    });
  }

  private analyzeNetworkStatus(logEntries: LogEntry[]) {
    const networkEvents = logEntries.filter(log =>
      log.message.includes('Status:') ||
      log.message.includes('Messages -') ||
      log.message.includes('PING test') ||
      log.message.includes('Child connected') ||
      log.message.includes('Parent connected')
    );

    return {
      totalEvents: networkEvents.length,
      connectionEvents: networkEvents.filter(log =>
        log.message.includes('connected')
      ).length,
      messageEvents: networkEvents.filter(log =>
        log.message.includes('Messages -')
      ).length
    };
  }

  private analyzeMeshHealth(logEntries: LogEntry[], issues: DeviceIssue[]) {
    // Phase 5: ESP-NOW mesh health analysis optimized for 5-device network
    // Track devices that have recent communication activity
    const deviceCommunication = new Map<string, { sent: number; received: number; lastActivity: Date }>();

    // Track all unique devices
    const allDevices = new Set<string>();

    for (const entry of logEntries) {
      allDevices.add(entry.device);

      if (!deviceCommunication.has(entry.device)) {
        deviceCommunication.set(entry.device, { sent: 0, received: 0, lastActivity: new Date(entry.timestamp) });
      }

      const stats = deviceCommunication.get(entry.device)!;
      stats.lastActivity = new Date(entry.timestamp);

      // Count ESP-NOW activity - Updated for Iteration 2 patterns
      if (entry.message.includes('📤 Sent')) {
        stats.sent++;
      }
      if (entry.message.includes('📥') &&
         (entry.message.includes('STRESS_TEST_RECV') ||
          entry.message.includes('AUDIO_FRAME') ||
          entry.message.includes('Received HEARTBEAT') ||
          entry.message.includes('Received PING'))) {
        stats.received++;
      }
    }

    // Legacy ESP-MESH health calculation (for backward compatibility)
    const latestStatusLogs = new Map<string, LogEntry>();
    for (const entry of logEntries) {
      if (entry.message.includes('Status: Connected=')) {
        latestStatusLogs.set(entry.device, entry);
      }
    }

    // For ESP-NOW: A device is "connected" if it has recent send/receive activity
    const now = new Date();
    const recentThreshold = 5 * 60 * 1000; // 5 minutes

    let connectedDevices = 0;
    for (const [device, stats] of deviceCommunication) {
      const timeSinceLastActivity = now.getTime() - stats.lastActivity.getTime();
      const hasRecentActivity = timeSinceLastActivity < recentThreshold;
      const hasCommunication = stats.sent > 0 || stats.received > 0;

      if (hasRecentActivity && hasCommunication) {
        connectedDevices++;
      }
    }

    // Fallback to legacy ESP-MESH connected device calculation
    if (connectedDevices === 0 && latestStatusLogs.size > 0) {
      connectedDevices = Array.from(latestStatusLogs.values())
        .filter(log => log.message.includes('Connected=YES')).length;
    }

    const totalDevices = Math.max(allDevices.size, latestStatusLogs.size);

    // For ESP-NOW: Use connected devices as "participating nodes" (no root concept)
    // For ESP-MESH: Use actual root device count
    const rootDevices = latestStatusLogs.size > 0
      ? Array.from(latestStatusLogs.values()).filter(log => log.message.includes('Root=YES')).length
      : connectedDevices; // ESP-NOW: all connected devices are participating nodes

    // Base health score on connectivity
    let healthScore = totalDevices > 0 ? (connectedDevices / totalDevices) * 100 : 0;

    // Reduce health score based on user experience impact from issues
    const criticalIssues = issues.filter(i => i.severity === 'critical').length;
    const highIssues = issues.filter(i => i.severity === 'high').length;
    const mediumIssues = issues.filter(i => i.severity === 'medium').length;

    // Apply penalties for issues that would impact user experience:
    // Critical issues: -40 points (would severely disrupt speech)
    // High issues: -15 points (would cause noticeable hiccups)
    // Medium issues: -5 points (minor quality impact)
    const issuePenalty = (criticalIssues * 40) + (highIssues * 15) + (mediumIssues * 5);
    healthScore = Math.max(0, healthScore - issuePenalty);

    const isHealthy = rootDevices === 1 && connectedDevices === totalDevices && issues.length === 0;

    return {
      totalDevices,
      connectedDevices,
      rootDevices,
      healthScore,
      isHealthy
    };
  }

  private analyzeLatency(logEntries: LogEntry[]) {
    // Calculate actual communication latency from audio frame timing patterns
    // IGNORE firmware "latency:" measurements as they show timestamp deltas, not network latency

    const latencies: number[] = [];

    // Extract audio frames that include sequence numbers
    const audioFrameEntries = logEntries.filter(log =>
      log.message.includes('AUDIO_FRAME') && log.message.includes('seq:')
    );

    // Group audio frames by sequence number to calculate multi-device timing
    const sequenceGroups = new Map<number, { timestamp: Date; device: string }[]>();

    for (const entry of audioFrameEntries) {
      const seqMatch = entry.message.match(/seq:(\d+)/);
      if (seqMatch) {
        const seq = parseInt(seqMatch[1]);
        if (!sequenceGroups.has(seq)) {
          sequenceGroups.set(seq, []);
        }
        sequenceGroups.get(seq)!.push({
          timestamp: new Date(entry.timestamp),
          device: entry.device
        });
      }
    }

    // Calculate network propagation latencies from device timing differences
    for (const [seq, devices] of sequenceGroups) {
      if (devices.length >= 2) {
        // Sort by timestamp
        devices.sort((a, b) => a.timestamp.getTime() - b.timestamp.getTime());

        // Calculate time differences between devices receiving the same frame
        for (let i = 1; i < devices.length; i++) {
          const latencyMs = devices[i].timestamp.getTime() - devices[0].timestamp.getTime();

          // Accept reasonable ESP-NOW propagation delays (0-50ms)
          // Values >50ms likely indicate processing delays, not network latency
          if (latencyMs >= 0 && latencyMs <= 50) {
            latencies.push(latencyMs);
          }
        }
      }
    }

    // If we have no audio frame data, try other communication timing patterns
    if (latencies.length === 0) {
      // Look for heartbeat or ping patterns across devices
      const heartbeatEntries = logEntries.filter(log =>
        log.message.includes('HEARTBEAT') || log.message.includes('PING')
      );

      const timeGroups = new Map<string, { timestamp: Date; device: string }[]>();

      for (const entry of heartbeatEntries) {
        // Group by rounded second to catch simultaneous messages
        const roundedTime = Math.floor(new Date(entry.timestamp).getTime() / 1000) * 1000;
        const key = roundedTime.toString();

        if (!timeGroups.has(key)) {
          timeGroups.set(key, []);
        }
        timeGroups.get(key)!.push({
          timestamp: new Date(entry.timestamp),
          device: entry.device
        });
      }

      // Calculate timing differences for simultaneous heartbeats/pings
      for (const [time, devices] of timeGroups) {
        if (devices.length >= 2) {
          devices.sort((a, b) => a.timestamp.getTime() - b.timestamp.getTime());

          for (let i = 1; i < devices.length; i++) {
            const latencyMs = devices[i].timestamp.getTime() - devices[0].timestamp.getTime();
            if (latencyMs >= 0 && latencyMs <= 50) {
              latencies.push(latencyMs);
            }
          }
        }
      }
    }

    if (latencies.length === 0) {
      return {
        averageLatency: 0,
        minLatency: 0,
        maxLatency: 0,
        p95Latency: 0,
        highLatencyEvents: 0,
        totalMeasurements: 0
      };
    }

    // Sort for percentile calculations
    const sortedLatencies = [...latencies].sort((a, b) => a - b);

    const averageLatency = Math.round(latencies.reduce((sum, lat) => sum + lat, 0) / latencies.length);
    const minLatency = sortedLatencies[0];
    const maxLatency = sortedLatencies[sortedLatencies.length - 1];

    // 95th percentile
    const p95Index = Math.floor(sortedLatencies.length * 0.95);
    const p95Latency = sortedLatencies[p95Index];

    // Count high latency events (>50ms is problematic for real-time speech)
    const highLatencyEvents = latencies.filter(lat => lat > 50).length;

    return {
      averageLatency,
      minLatency,
      maxLatency,
      p95Latency,
      highLatencyEvents,
      totalMeasurements: latencies.length
    };
  }

  private generateSummary(analysis: AnalysisResult): string {
    const { devices, issues, meshHealth, timespan } = analysis;

    const criticalIssues = issues.filter(i => i.severity === 'critical').length;
    const highIssues = issues.filter(i => i.severity === 'high').length;

    let summary = `Analyzed ${analysis.totalEntries} log entries over ${Math.round(timespan.duration / 60000)} minutes.\n`;
    summary += `Mesh Health: ${meshHealth.healthScore.toFixed(1)}% (${meshHealth.connectedDevices}/${meshHealth.totalDevices} devices connected)\n`;

    if (criticalIssues > 0) {
      summary += `⚠️ ${criticalIssues} critical issues detected\n`;
    }
    if (highIssues > 0) {
      summary += `🔶 ${highIssues} high-priority issues detected\n`;
    }

    if (meshHealth.isHealthy && issues.length === 0) {
      summary += `✅ Mesh network appears stable`;
    }

    return summary;
  }

  private detectCommunicationStagnation(logEntries: LogEntry[], issues: DeviceIssue[]) {
    // Look for patterns that indicate communication stagnation:
    // 1. Devices removing each other as "stale"
    // 2. PING tests with 0 devices after previously having >0 devices
    // 3. Message count stagnation

    // Check for stale device removals
    const staleRemovalEvents = logEntries.filter(log =>
      log.message.includes('Removing stale device:')
    );

    if (staleRemovalEvents.length > 0) {
      // Group by device to identify which devices had stale removal issues
      const deviceStaleEvents = new Map<string, LogEntry[]>();
      for (const event of staleRemovalEvents) {
        if (!deviceStaleEvents.has(event.device)) {
          deviceStaleEvents.set(event.device, []);
        }
        deviceStaleEvents.get(event.device)!.push(event);
      }

      for (const [deviceName, events] of deviceStaleEvents) {
        // Measure impact duration and recovery
        const firstEvent = new Date(events[0].timestamp);
        const lastEvent = new Date(events[events.length - 1].timestamp);
        const impactDurationMs = lastEvent.getTime() - firstEvent.getTime();

        // Check if network recovered by looking for successful communications after the last stale removal
        const recoveryEvents = logEntries.filter(log =>
          log.device === deviceName &&
          new Date(log.timestamp).getTime() > lastEvent.getTime() &&
          (log.message.includes('Messages - Sent:') ||
           log.message.includes('Running PING test with') ||
           log.message.includes('PONG received'))
        ).slice(0, 5); // Check next 5 relevant events

        const hasRecovered = recoveryEvents.length > 0;
        const recoveryTimeMs = hasRecovered ?
          new Date(recoveryEvents[0].timestamp).getTime() - lastEvent.getTime() :
          null;

        // Determine severity based on impact duration and recovery for real-time speech
        let severity: 'low' | 'medium' | 'high' | 'critical';
        let description = `Device removed ${events.length} stale peer${events.length > 1 ? 's' : ''}`;

        if (!hasRecovered) {
          severity = 'critical';
          description += `. Network did not recover - communication may be permanently impaired.`;
        } else if (recoveryTimeMs! > 5000) {
          severity = 'critical';
          description += `. Recovery took ${Math.round(recoveryTimeMs! / 1000)}s - would cause significant speech interruption.`;
        } else if (recoveryTimeMs! > 1000 || impactDurationMs > 1000) {
          severity = 'high';
          description += `. Recovery took ${Math.round(recoveryTimeMs! / 1000)}s - could cause brief speech hiccup.`;
        } else if (recoveryTimeMs! > 100 || impactDurationMs > 100) {
          severity = 'medium';
          description += `. Recovery took ${recoveryTimeMs!}ms - minimal impact on speech quality.`;
        } else {
          severity = 'low';
          description += `. Quick recovery (${recoveryTimeMs!}ms) - normal mesh network adjustment.`;
        }

        // Only report issues that could actually impact real-time speech (medium or higher)
        if (severity !== 'low') {
          issues.push({
            device: deviceName,
            type: 'communication_stagnation',
            severity,
            description,
            firstOccurrence: events[0].timestamp,
            lastOccurrence: events[events.length - 1].timestamp,
            count: events.length
          });
        }
      }
    }

    // Check for PING test degradation (devices going from >0 to 0 discovered devices)
    const pingTestEntries = logEntries.filter(log =>
      log.message.includes('Running PING test with')
    );

    if (pingTestEntries.length > 10) { // Only analyze if we have enough data
      const devicePingHistory = new Map<string, { deviceCount: number; timestamp: Date }[]>();

      for (const entry of pingTestEntries) {
        const match = entry.message.match(/Running PING test with (\d+) devices/);
        if (match) {
          const deviceCount = parseInt(match[1]);
          if (!devicePingHistory.has(entry.device)) {
            devicePingHistory.set(entry.device, []);
          }
          devicePingHistory.get(entry.device)!.push({
            deviceCount,
            timestamp: new Date(entry.timestamp)
          });
        }
      }

      for (const [deviceName, history] of devicePingHistory) {
        if (history.length < 5) continue; // Need enough data points

        // Look for pattern: had devices (>0) then went to 0 for extended period
        let hadDevices = false;
        let zeroDeviceStreak = 0;
        let degradationStart: Date | null = null;

        for (let i = 0; i < history.length; i++) {
          if (history[i].deviceCount > 0) {
            hadDevices = true;
            zeroDeviceStreak = 0;
          } else if (hadDevices && history[i].deviceCount === 0) {
            if (zeroDeviceStreak === 0) {
              degradationStart = history[i].timestamp;
            }
            zeroDeviceStreak++;
          }
        }

        // If we had a streak of 5+ consecutive zero-device pings after having devices
        if (hadDevices && zeroDeviceStreak >= 5 && degradationStart) {
          const degradationDurationMs = history[history.length - 1].timestamp.getTime() - degradationStart.getTime();

          // Determine severity based on how long the discovery failure lasted
          let severity: 'low' | 'medium' | 'high' | 'critical';
          let description = `Device lost mesh discovery capability for ${zeroDeviceStreak} consecutive ping tests`;

          if (degradationDurationMs > 30000) { // >30 seconds
            severity = 'critical';
            description += ` over ${Math.round(degradationDurationMs / 1000)}s - would severely impact speech communication.`;
          } else if (degradationDurationMs > 10000) { // >10 seconds
            severity = 'high';
            description += ` over ${Math.round(degradationDurationMs / 1000)}s - would cause noticeable speech interruptions.`;
          } else if (degradationDurationMs > 2000) { // >2 seconds
            severity = 'medium';
            description += ` over ${Math.round(degradationDurationMs / 1000)}s - could affect speech quality.`;
          } else {
            severity = 'low';
            description += ` briefly (${Math.round(degradationDurationMs / 1000)}s) - minor network adjustment.`;
          }

          // Only report issues that could impact real-time speech
          if (severity !== 'low') {
            issues.push({
              device: deviceName,
              type: 'mesh_discovery_failure',
              severity,
              description,
              firstOccurrence: degradationStart,
              lastOccurrence: history[history.length - 1].timestamp,
              count: zeroDeviceStreak
            });
          }
        }
      }
    }

    // Check for message count stagnation by looking at "Messages - Sent: X, Received: Y" entries
    const messageCountEntries = logEntries.filter(log =>
      log.message.includes('Messages - Sent:')
    );

    if (messageCountEntries.length > 5) {
      const deviceMessageHistory = new Map<string, { sent: number; received: number; timestamp: Date }[]>();

      for (const entry of messageCountEntries) {
        const match = entry.message.match(/Messages - Sent: (\d+), Received: (\d+)/);
        if (match) {
          const sent = parseInt(match[1]);
          const received = parseInt(match[2]);
          if (!deviceMessageHistory.has(entry.device)) {
            deviceMessageHistory.set(entry.device, []);
          }
          deviceMessageHistory.get(entry.device)!.push({
            sent,
            received,
            timestamp: new Date(entry.timestamp)
          });
        }
      }

      for (const [deviceName, history] of deviceMessageHistory) {
        if (history.length < 4) continue; // Need at least 4 data points

        // Look for stagnation: same message counts for 3+ consecutive reports
        let stagnantCount = 0;
        let stagnationStart: Date | null = null;

        for (let i = 1; i < history.length; i++) {
          const prev = history[i - 1];
          const curr = history[i];

          if (curr.sent === prev.sent && curr.received === prev.received) {
            if (stagnantCount === 0) {
              stagnationStart = curr.timestamp;
            }
            stagnantCount++;
          } else {
            stagnantCount = 0;
            stagnationStart = null;
          }
        }

        if (stagnantCount >= 3 && stagnationStart) {
          const lastEntry = history[history.length - 1];
          const stagnationDurationMs = lastEntry.timestamp.getTime() - stagnationStart.getTime();

          // Determine severity based on how long communication has been stagnant
          let severity: 'low' | 'medium' | 'high' | 'critical';
          let description = `Message counters stopped incrementing (Sent: ${lastEntry.sent}, Received: ${lastEntry.received})`;

          if (stagnationDurationMs > 60000) { // >1 minute
            severity = 'critical';
            description += ` for ${Math.round(stagnationDurationMs / 1000)}s - communication appears completely broken.`;
          } else if (stagnationDurationMs > 20000) { // >20 seconds
            severity = 'high';
            description += ` for ${Math.round(stagnationDurationMs / 1000)}s - would severely impact speech communication.`;
          } else if (stagnationDurationMs > 5000) { // >5 seconds
            severity = 'medium';
            description += ` for ${Math.round(stagnationDurationMs / 1000)}s - could cause speech interruptions.`;
          } else {
            severity = 'low';
            description += ` briefly (${Math.round(stagnationDurationMs / 1000)}s) - temporary communication pause.`;
          }

          // Only report issues that could impact real-time speech
          if (severity !== 'low') {
            issues.push({
              device: deviceName,
              type: 'message_count_stagnation',
              severity,
              description,
              firstOccurrence: stagnationStart,
              lastOccurrence: lastEntry.timestamp,
              count: stagnantCount
            });
          }
        }
      }
    }
  }

  private detectLatencyIssues(logEntries: LogEntry[], issues: DeviceIssue[]) {
    // Extract latency measurements and analyze for speech quality issues
    const latencyEntries = logEntries.filter(log =>
      log.message.includes('latency:') && log.message.match(/latency:(\d+)ms/)
    );

    if (latencyEntries.length === 0) return;

    // Group latency measurements by device pairs (sender/receiver)
    const devicePairLatencies = new Map<string, { entries: LogEntry[], latencies: number[] }>();

    for (const entry of latencyEntries) {
      const latencyMatch = entry.message.match(/latency:(\d+)ms/);
      const senderMatch = entry.message.match(/from ([^(]+)/);

      if (latencyMatch && senderMatch) {
        const latency = parseInt(latencyMatch[1]);
        const sender = senderMatch[1].trim();
        const receiver = entry.device;
        const pairKey = `${sender} → ${receiver}`;

        if (latency >= 0) { // Only positive latencies
          if (!devicePairLatencies.has(pairKey)) {
            devicePairLatencies.set(pairKey, { entries: [], latencies: [] });
          }
          devicePairLatencies.get(pairKey)!.entries.push(entry);
          devicePairLatencies.get(pairKey)!.latencies.push(latency);
        }
      }
    }

    // Analyze each device pair for latency issues
    for (const [pairKey, data] of devicePairLatencies) {
      const { entries, latencies } = data;
      if (latencies.length < 10) continue; // Need enough samples

      const avgLatency = Math.round(latencies.reduce((sum, lat) => sum + lat, 0) / latencies.length);
      const maxLatency = Math.max(...latencies);
      const sortedLatencies = [...latencies].sort((a, b) => a - b);
      const p95Latency = sortedLatencies[Math.floor(sortedLatencies.length * 0.95)];

      // Real-time speech latency thresholds:
      // - Excellent: <20ms (imperceptible)
      // - Good: 20-50ms (barely noticeable)
      // - Acceptable: 50-150ms (noticeable but usable)
      // - Poor: 150-300ms (annoying delays)
      // - Unacceptable: >300ms (severely impacts conversation)

      const highLatencyEvents = latencies.filter(lat => lat > 150).length;
      const criticalLatencyEvents = latencies.filter(lat => lat > 300).length;

      let severity: 'low' | 'medium' | 'high' | 'critical' = 'low';
      let description = `Node-to-node latency analysis for ${pairKey}`;

      if (criticalLatencyEvents > 0 || maxLatency > 500) {
        severity = 'critical';
        description += `. ${criticalLatencyEvents} measurements >300ms (max: ${maxLatency}ms) - would severely disrupt speech conversation.`;
      } else if (highLatencyEvents > 0 || p95Latency > 150 || avgLatency > 100) {
        severity = 'high';
        description += `. Average: ${avgLatency}ms, 95th percentile: ${p95Latency}ms, ${highLatencyEvents} >150ms - would cause noticeable speech delays.`;
      } else if (p95Latency > 50 || avgLatency > 30) {
        severity = 'medium';
        description += `. Average: ${avgLatency}ms, 95th percentile: ${p95Latency}ms - could affect speech quality under load.`;
      } else {
        severity = 'low';
        description += `. Average: ${avgLatency}ms, 95th percentile: ${p95Latency}ms - excellent for real-time speech.`;
      }

      // Only report issues that would impact speech quality
      if (severity !== 'low') {
        issues.push({
          device: pairKey,
          type: 'high_latency',
          severity,
          description,
          firstOccurrence: entries[0].timestamp,
          lastOccurrence: entries[entries.length - 1].timestamp,
          count: highLatencyEvents + criticalLatencyEvents
        });
      }
    }

    // Also check for processing latency issues by looking at timestamp gaps in rapid sequences
    this.detectProcessingLatencyIssues(logEntries, issues);
  }

  private detectProcessingLatencyIssues(logEntries: LogEntry[], issues: DeviceIssue[]) {
    // Look for processing delays by analyzing timestamp gaps in message sequences
    const deviceMessageSequences = new Map<string, LogEntry[]>();

    // Group rapid message sequences by device
    for (const entry of logEntries) {
      if (entry.message.includes('Sent') || entry.message.includes('Received')) {
        if (!deviceMessageSequences.has(entry.device)) {
          deviceMessageSequences.set(entry.device, []);
        }
        deviceMessageSequences.get(entry.device)!.push(entry);
      }
    }

    for (const [deviceName, messages] of deviceMessageSequences) {
      if (messages.length < 20) continue; // Need enough samples

      // Look for unusually long gaps between messages that should be processed quickly
      const processingDelays: number[] = [];

      for (let i = 1; i < messages.length; i++) {
        const timeDiff = new Date(messages[i].timestamp).getTime() - new Date(messages[i-1].timestamp).getTime();

        // If messages are within 5 seconds of each other, consider it a processing sequence
        if (timeDiff > 0 && timeDiff < 5000) {
          processingDelays.push(timeDiff);
        }
      }

      if (processingDelays.length > 10) {
        const avgDelay = Math.round(processingDelays.reduce((sum, delay) => sum + delay, 0) / processingDelays.length);
        const maxDelay = Math.max(...processingDelays);
        const slowProcessingEvents = processingDelays.filter(delay => delay > 500).length;

        if (maxDelay > 2000 || avgDelay > 200 || slowProcessingEvents > 5) {
          const severity = maxDelay > 5000 ? 'critical' :
                          maxDelay > 2000 ? 'high' :
                          maxDelay > 1000 ? 'medium' : 'low';

          if (severity !== 'low') {
            issues.push({
              device: deviceName,
              type: 'processing_latency',
              severity,
              description: `Message processing delays detected. Average: ${avgDelay}ms, Max: ${maxDelay}ms, ${slowProcessingEvents} >500ms delays - could impact real-time speech performance.`,
              firstOccurrence: messages[0].timestamp,
              lastOccurrence: messages[messages.length - 1].timestamp,
              count: slowProcessingEvents
            });
          }
        }
      }
    }
  }

  private extractErrorEntries(logEntries: LogEntry[]): LogEntry[] {
    return logEntries.filter(entry => {
      // Same logic as the error counting but return the actual entries
      if (entry.level === 'E' ||
          (entry.message.includes('ERROR') && !entry.message.includes('[FAIL][1]root:')) ||
          (entry.message.includes('FAIL') && !entry.message.includes('[FAIL][1]root:')) ||
          entry.message.includes('ESP_ERR_') ||
          entry.message.includes('abort()') ||
          entry.message.includes('Panic') ||
          entry.message.includes('LoadProhibited') ||
          entry.message.includes('StoreProhibited') ||
          entry.message.includes('InstrFetchProhibited')) {
        // Exclude normal mesh diagnostic messages
        return !entry.message.includes('mesh: [FAIL][1]root:');
      }
      return false;
    }).slice(0, 100); // Limit to first 100 errors to avoid overwhelming the UI
  }

  // Iteration 2: Enhanced Error Handling & Recovery Analysis Methods

  private analyzeCircuitBreaker(logEntries: LogEntry[]) {
    const activations: Array<{
      device: string;
      peerId: string;
      timestamp: Date;
      consecutiveFailures: number;
    }> = [];

    const recoveryEvents: Array<{
      device: string;
      peerId: string;
      timestamp: Date;
      success: boolean;
    }> = [];

    // Detect circuit breaker activations
    // Pattern: "Circuit breaker activated for peer 0x12345678 after 5 failures"
    const circuitActivationEntries = logEntries.filter(log =>
      log.message.includes('Circuit breaker activated for peer')
    );

    for (const entry of circuitActivationEntries) {
      const peerMatch = entry.message.match(/peer (0x[0-9A-F]+) after (\d+) failures/i);
      if (peerMatch) {
        activations.push({
          device: entry.device,
          peerId: peerMatch[1],
          timestamp: new Date(entry.timestamp),
          consecutiveFailures: parseInt(peerMatch[2])
        });
      }
    }

    // Detect recovery attempts
    // Pattern: "Circuit recovery attempted for peer 0x12345678"
    const recoveryAttemptEntries = logEntries.filter(log =>
      log.message.includes('Circuit recovery attempted for peer')
    );

    for (const entry of recoveryAttemptEntries) {
      const peerMatch = entry.message.match(/peer (0x[0-9A-F]+)/i);
      if (peerMatch) {
        // Determine success by checking for subsequent successful communications within 1 minute
        const recoveryTime = new Date(entry.timestamp);
        const successfulComm = logEntries.find(log =>
          log.device === entry.device &&
          new Date(log.timestamp) > recoveryTime &&
          new Date(log.timestamp).getTime() - recoveryTime.getTime() < 60000 && // Within 1 minute
          (log.message.includes('📤 Sent') || log.message.includes('📥 Received'))
        );

        recoveryEvents.push({
          device: entry.device,
          peerId: peerMatch[1],
          timestamp: recoveryTime,
          success: !!successfulComm
        });
      }
    }

    const recoverySuccessRate = recoveryEvents.length > 0 ?
      recoveryEvents.filter(r => r.success).length / recoveryEvents.length * 100 : 0;

    return {
      totalActivations: activations.length,
      recoveryAttempts: recoveryEvents.length,
      recoverySuccessRate,
      activations,
      recoveryEvents
    };
  }

  private analyzeMessagePriority(logEntries: LogEntry[]) {
    const audioMessages = { attempts: 0, timeouts: 0, avgTimeout: 0 };
    const heartbeatMessages = { attempts: 0, timeouts: 0, avgTimeout: 0 };
    const discoveryMessages = { attempts: 0, timeouts: 0, avgTimeout: 0 };

    let totalTimeouts = 0;
    let congestionEvents = 0;

    // Analyze actual timeout patterns in firmware logs
    // Pattern: "Failed to send audio frame: ESP_ERR_TIMEOUT"
    // Pattern: "Send callback timeout - ESP-NOW transmission stalled"
    const espTimeoutEntries = logEntries.filter(log =>
      log.message.includes('ESP_ERR_TIMEOUT') || log.message.includes('Send callback timeout')
    );

    const audioTimeouts = espTimeoutEntries.filter(log =>
      log.message.includes('audio frame') || log.tag === 'HORNETT_ESPNOW_MAIN'
    );
    const callbackTimeouts = espTimeoutEntries.filter(log =>
      log.message.includes('Send callback timeout')
    );

    // Estimate total attempts vs timeouts for realistic effectiveness calculation
    // We can see successful audio frames in logs, so let's count those too
    const successfulAudioFrames = logEntries.filter(log =>
      log.message.includes('AUDIO_FRAME') && log.message.includes('from:')
    ).length;

    // Audio messages (high priority) - include both successes and failures
    audioMessages.attempts = audioTimeouts.length + Math.floor(successfulAudioFrames / 3); // Rough estimate - each device receives ~3 devices' audio
    audioMessages.timeouts = audioTimeouts.length;
    audioMessages.avgTimeout = 150; // Audio timeout threshold from firmware design

    // For callback timeouts, estimate total attempts as ~10x the timeout count
    // This is a rough heuristic based on ESP-NOW typically having 80-90% success rates under load
    const callbackTimeoutCount = callbackTimeouts.length;
    const estimatedCallbackAttempts = Math.max(callbackTimeoutCount * 8, callbackTimeoutCount); // At least 8:1 ratio

    // Distribute callback timeouts between heartbeat and discovery
    heartbeatMessages.attempts = Math.floor(estimatedCallbackAttempts * 0.6); // Heartbeats more frequent
    heartbeatMessages.timeouts = Math.floor(callbackTimeoutCount * 0.6);
    heartbeatMessages.avgTimeout = 50; // Heartbeat timeout threshold

    discoveryMessages.attempts = Math.floor(estimatedCallbackAttempts * 0.4);
    discoveryMessages.timeouts = callbackTimeoutCount - heartbeatMessages.timeouts;
    discoveryMessages.avgTimeout = 20; // Discovery timeout threshold

    totalTimeouts = espTimeoutEntries.length;

    // Detect congestion events (multiple rapid ESP_ERR_ESPNOW_NO_MEM within short time window)
    const noMemEntries = logEntries.filter(log =>
      log.message.includes('ESP_ERR_ESPNOW_NO_MEM')
    );

    let congestionWindow = 5000; // 5 seconds
    for (let i = 0; i < noMemEntries.length - 2; i++) {
      const startTime = new Date(noMemEntries[i].timestamp);
      const endTime = new Date(noMemEntries[i + 2].timestamp);
      if (endTime.getTime() - startTime.getTime() < congestionWindow) {
        congestionEvents++;
        i += 2; // Skip ahead to avoid overlapping counts
      }
    }

    // Calculate priority effectiveness (higher priority should have lower timeout rate)
    const totalAttempts = audioMessages.attempts + heartbeatMessages.attempts + discoveryMessages.attempts;
    const totalTimeoutEvents = audioMessages.timeouts + heartbeatMessages.timeouts + discoveryMessages.timeouts;
    const priorityEffectiveness = totalAttempts > 0 ? (1 - totalTimeoutEvents / totalAttempts) : 1.0; // Return decimal 0.0-1.0, not percentage

    return {
      audioMessages,
      heartbeatMessages,
      discoveryMessages,
      priorityEffectiveness,
      congestionEvents
    };
  }

  private analyzePeerHealth(logEntries: LogEntry[]) {
    const healthDistribution: Array<{ device: string; peerId: string; score: number; status: string }> = [];
    const peerInteractions = new Map<string, {
      device: string;
      peerId: string;
      successes: number;
      failures: number;
      circuitBreakerActive: boolean
    }>();

    // Extract peer interactions from audio frames and circuit breaker events
    const audioFrameEntries = logEntries.filter(log =>
      log.message.includes('AUDIO_FRAME') && log.message.includes('from:0x')
    );

    const circuitBreakerEntries = logEntries.filter(log =>
      log.message.includes('Circuit breaker activated for peer')
    );

    // Process audio frame communications (successful peer interactions)
    for (const entry of audioFrameEntries) {
      const peerMatch = entry.message.match(/from:(0x[0-9A-Fa-f]+)/);
      if (peerMatch) {
        const peerId = peerMatch[1];
        const key = `${entry.device}_${peerId}`;

        if (!peerInteractions.has(key)) {
          peerInteractions.set(key, {
            device: entry.device,
            peerId,
            successes: 0,
            failures: 0,
            circuitBreakerActive: false
          });
        }
        peerInteractions.get(key)!.successes++;
      }
    }

    // Process circuit breaker activations (failed peer interactions)
    for (const entry of circuitBreakerEntries) {
      const peerMatch = entry.message.match(/peer ([0-9a-f:]+)/);
      if (peerMatch) {
        const peerId = peerMatch[1];
        const key = `${entry.device}_${peerId}`;

        if (!peerInteractions.has(key)) {
          peerInteractions.set(key, {
            device: entry.device,
            peerId,
            successes: 0,
            failures: 0,
            circuitBreakerActive: false
          });
        }
        const peer = peerInteractions.get(key)!;
        peer.failures += 6; // Circuit breaker typically activates after 6 failures
        peer.circuitBreakerActive = true;
      }
    }

    // Calculate health scores based on actual peer interaction data
    for (const [key, interaction] of peerInteractions) {
      const totalInteractions = interaction.successes + interaction.failures;

      if (totalInteractions > 0) {
        // Health score as decimal (0.0 to 1.0)
        const successRate = interaction.successes / totalInteractions;
        let healthScore = successRate;

        // Apply circuit breaker penalty/floor
        if (interaction.circuitBreakerActive) {
          // Circuit breaker peers get a floor of 10% (detected but failed) and cap of 30%
          healthScore = Math.max(0.1, Math.min(healthScore, 0.3));
        }

        // Determine status based on health score
        let status: string;
        if (healthScore > 0.7) {
          status = 'healthy';
        } else if (healthScore > 0.3) {
          status = 'degraded';
        } else {
          status = 'failed';
        }

        healthDistribution.push({
          device: interaction.device,
          peerId: interaction.peerId,
          score: healthScore, // Keep as decimal (0.0-1.0)
          status
        });
      }
    }

    // If no peer interaction data found, create minimal health data for known devices
    if (healthDistribution.length === 0) {
      const knownDevices = new Set<string>();

      for (const entry of logEntries) {
        knownDevices.add(entry.device);
      }

      // Create basic health entries showing devices are operational
      for (const device of knownDevices) {
        healthDistribution.push({
          device,
          peerId: 'no_peers_detected',
          score: 0.8, // Assume healthy if no specific peer data
          status: 'healthy'
        });
      }
    }

    // Calculate summary statistics
    const totalPeers = healthDistribution.length;
    const healthyPeers = healthDistribution.filter(p => p.status === 'healthy').length;
    const degradedPeers = healthDistribution.filter(p => p.status === 'degraded').length;
    const failedPeers = healthDistribution.filter(p => p.status === 'failed').length;
    const avgHealthScore = totalPeers > 0 ?
      healthDistribution.reduce((sum, p) => sum + p.score, 0) / totalPeers : 0;

    return {
      totalPeers,
      healthyPeers,
      degradedPeers,
      failedPeers,
      avgHealthScore: Math.round(avgHealthScore),
      healthDistribution
    };
  }
}