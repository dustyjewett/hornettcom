import { SerialPort } from 'serialport';
import { ReadlineParser } from '@serialport/parser-readline';

export interface LogEntry {
  timestamp: Date;
  device: string;
  line: string;
  level: string;
  tag: string;
  message: string;
}

export interface Device {
  path: string;
  name: string;
  status: DeviceStatus;
  lastSeen: Date;
  messagesReceived: number;
  messagesSent: number;
  errors: number;
  port?: SerialPort;
  parser?: ReadlineParser;
}

export type DeviceStatus = 'connected' | 'disconnected' | 'error';

export interface Capture {
  id: string;
  name: string;
  startTime: Date;
  endTime: Date | null;
  status: 'active' | 'completed' | 'error';
  logCount: number;
  filePath: string;
  metadataPath: string;
}

export interface DeviceIssue {
  device: string;
  type: string;
  severity: 'low' | 'medium' | 'high' | 'critical';
  description: string;
  firstOccurrence: Date;
  lastOccurrence: Date;
  count: number;
}

export interface AnalysisResult {
  captureId: string;
  totalEntries: number;
  timespan: {
    start: Date;
    end: Date;
    duration: number;
  };
  devices: Array<{
    name: string;
    displayName: string; // Phase 5: Human-readable device type name
    totalLogs: number;
    errors: number;
    reboots: number;
    lastSeen: Date;
    messagesSent: number;
    messagesReceived: number;
    role: string;
    connected: boolean;
    layer: number;
  }>;
  issues: DeviceIssue[];
  errorEntries: LogEntry[];
  networkStatus: {
    totalEvents: number;
    connectionEvents: number;
    messageEvents: number;
  };
  meshHealth: {
    totalDevices: number;
    connectedDevices: number;
    rootDevices: number;
    healthScore: number;
    isHealthy: boolean;
  };
  latencyAnalysis: {
    averageLatency: number;
    minLatency: number;
    maxLatency: number;
    p95Latency: number;
    highLatencyEvents: number;
    totalMeasurements: number;
  };
  // Iteration 2: Enhanced Error Handling & Recovery Analysis
  circuitBreakerAnalysis: {
    totalActivations: number;
    recoveryAttempts: number;
    recoverySuccessRate: number;
    activations: Array<{
      device: string;
      peerId: string;
      timestamp: Date;
      consecutiveFailures: number;
    }>;
    recoveryEvents: Array<{
      device: string;
      peerId: string;
      timestamp: Date;
      success: boolean;
    }>;
  };
  messagePriorityAnalysis: {
    audioMessages: { attempts: number; timeouts: number; avgTimeout: number };
    heartbeatMessages: { attempts: number; timeouts: number; avgTimeout: number };
    discoveryMessages: { attempts: number; timeouts: number; avgTimeout: number };
    priorityEffectiveness: number;
    congestionEvents: number;
  };
  peerHealthAnalysis: {
    totalPeers: number;
    healthyPeers: number;
    degradedPeers: number;
    failedPeers: number;
    avgHealthScore: number;
    healthDistribution: Array<{ device: string; peerId: string; score: number; status: string }>;
  };
  summary: string;
}