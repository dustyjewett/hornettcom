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

    for (const entry of logEntries) {
      if (!deviceStats.has(entry.device)) {
        deviceStats.set(entry.device, {
          name: entry.device,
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

      // Extract network statistics
      const sentMatch = entry.message.match(/Sent:\s*(\d+)/);
      if (sentMatch) {
        stats.messagesSent = parseInt(sentMatch[1]);
      }

      const receivedMatch = entry.message.match(/Received:\s*(\d+)/);
      if (receivedMatch) {
        stats.messagesReceived = parseInt(receivedMatch[1]);
      }

      // Extract mesh role
      if (entry.message.includes('Root=YES')) {
        stats.role = 'root';
      } else if (entry.message.includes('Root=NO')) {
        stats.role = 'child';
      }

      // Extract connection status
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

    return Array.from(deviceStats.values());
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

      // Check for message delivery failures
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
    }

    // Detect ping/pong communication stagnation
    this.detectCommunicationStagnation(logEntries, issues);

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
    const latestStatusLogs = new Map<string, LogEntry>();

    // Find latest status for each device
    for (const entry of logEntries) {
      if (entry.message.includes('Status: Connected=')) {
        latestStatusLogs.set(entry.device, entry);
      }
    }

    const connectedDevices = Array.from(latestStatusLogs.values())
      .filter(log => log.message.includes('Connected=YES')).length;

    const totalDevices = latestStatusLogs.size;

    const rootDevices = Array.from(latestStatusLogs.values())
      .filter(log => log.message.includes('Root=YES')).length;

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
              firstOccurrence: degradationStart.toISOString(),
              lastOccurrence: history[history.length - 1].timestamp.toISOString(),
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
              firstOccurrence: stagnationStart.toISOString(),
              lastOccurrence: lastEntry.timestamp.toISOString(),
              count: stagnantCount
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
}