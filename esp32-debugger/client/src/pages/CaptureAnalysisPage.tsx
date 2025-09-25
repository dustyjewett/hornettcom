import { useState, useEffect } from 'react';
import { useParams } from 'react-router-dom';
import { AlertTriangle, CheckCircle, XCircle, BarChart3, Users, Wifi, Clock } from 'lucide-react';

interface DeviceIssue {
  device: string;
  type: string;
  severity: 'low' | 'medium' | 'high' | 'critical';
  description: string;
  firstOccurrence: string;
  lastOccurrence: string;
  count: number;
}

interface LogEntry {
  timestamp: string;
  device: string;
  line: string;
  level: string;
  tag: string;
  message: string;
}

interface AnalysisResult {
  captureId: string;
  totalEntries: number;
  timespan: {
    start: string;
    end: string;
    duration: number;
  };
  devices: Array<{
    name: string;
    totalLogs: number;
    errors: number;
    reboots: number;
    lastSeen: string;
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
      timestamp: string;
      consecutiveFailures: number;
    }>;
    recoveryEvents: Array<{
      device: string;
      peerId: string;
      timestamp: string;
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

const CaptureAnalysisPage = () => {
  const { id } = useParams<{ id: string }>();
  const [loading, setLoading] = useState(true);
  const [analysis, setAnalysis] = useState<AnalysisResult | null>(null);
  const [error, setError] = useState<string | null>(null);

  useEffect(() => {
    if (id) {
      fetchAnalysis(id);
    }
  }, [id]);

  const fetchAnalysis = async (captureId: string) => {
    try {
      setLoading(true);
      setError(null);

      const response = await fetch(`http://localhost:3001/api/captures/${captureId}/analysis`);

      if (!response.ok) {
        throw new Error(`Analysis failed: ${response.status}`);
      }

      const data = await response.json();
      setAnalysis(data);
    } catch (error) {
      console.error('Failed to fetch analysis:', error);
      setError(error instanceof Error ? error.message : 'Failed to fetch analysis');
    } finally {
      setLoading(false);
    }
  };

  const formatDuration = (ms: number) => {
    const minutes = Math.floor(ms / 60000);
    const seconds = Math.floor((ms % 60000) / 1000);
    return `${minutes}m ${seconds}s`;
  };

  const getSeverityColor = (severity: string) => {
    switch (severity) {
      case 'critical': return 'bg-red-100 text-red-800 border-red-200';
      case 'high': return 'bg-orange-100 text-orange-800 border-orange-200';
      case 'medium': return 'bg-yellow-100 text-yellow-800 border-yellow-200';
      case 'low': return 'bg-blue-100 text-blue-800 border-blue-200';
      default: return 'bg-gray-100 text-gray-800 border-gray-200';
    }
  };

  const getSeverityIcon = (severity: string) => {
    switch (severity) {
      case 'critical': return <XCircle className="w-4 h-4" />;
      case 'high': return <AlertTriangle className="w-4 h-4" />;
      case 'medium': return <AlertTriangle className="w-4 h-4" />;
      case 'low': return <CheckCircle className="w-4 h-4" />;
      default: return <CheckCircle className="w-4 h-4" />;
    }
  };

  if (loading) {
    return (
      <div className="flex items-center justify-center h-full">
        <div className="text-gray-500">Analyzing capture...</div>
      </div>
    );
  }

  if (error) {
    return (
      <div className="flex items-center justify-center h-full">
        <div className="text-center">
          <div className="text-4xl mb-4">❌</div>
          <div className="text-gray-500">Analysis failed</div>
          <div className="text-sm text-gray-400 mt-2">{error}</div>
        </div>
      </div>
    );
  }

  if (!analysis) {
    return (
      <div className="flex items-center justify-center h-full">
        <div className="text-center">
          <div className="text-4xl mb-4">❌</div>
          <div className="text-gray-500">Analysis not found</div>
        </div>
      </div>
    );
  }

  return (
    <div className="flex flex-col h-full bg-slate-50">
      <div className="bg-white shadow-sm border-b border-slate-200 p-6">
        <div className="flex items-center space-x-3">
          <div className="p-2 bg-green-50 rounded-lg">
            <BarChart3 className="w-6 h-6 text-green-600" />
          </div>
          <div>
            <h2 className="text-3xl font-bold text-slate-900">Capture Analysis</h2>
            <p className="text-slate-600 mt-1">
              Detailed analysis of capture {analysis.captureId.substring(8, 16)}
            </p>
          </div>
        </div>
      </div>

      <div className="flex-1 overflow-y-auto p-6 space-y-6">
        {/* Summary Card */}
        <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
          <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
            <BarChart3 className="w-5 h-5 mr-2 text-blue-600" />
            Summary
          </h3>
          <div className="grid grid-cols-1 md:grid-cols-4 gap-4 mb-4">
            <div className="text-center p-4 bg-slate-50 rounded-lg">
              <div className="text-2xl font-bold text-slate-900">{analysis.totalEntries.toLocaleString()}</div>
              <div className="text-sm text-slate-600">Total Entries</div>
            </div>
            <div className="text-center p-4 bg-slate-50 rounded-lg">
              <div className="text-2xl font-bold text-slate-900">{formatDuration(analysis.timespan.duration)}</div>
              <div className="text-sm text-slate-600">Duration</div>
            </div>
            <div className="text-center p-4 bg-slate-50 rounded-lg">
              <div className="text-2xl font-bold text-slate-900">{analysis.devices.length}</div>
              <div className="text-sm text-slate-600">Devices</div>
            </div>
            <div className="text-center p-4 bg-slate-50 rounded-lg">
              <div className="text-2xl font-bold text-slate-900">{analysis.issues.length}</div>
              <div className="text-sm text-slate-600">Issues Found</div>
            </div>
          </div>
          <div className="bg-slate-50 rounded-lg p-4">
            <pre className="text-sm text-slate-700 whitespace-pre-wrap">{analysis.summary}</pre>
          </div>
        </div>

        {/* Mesh Health */}
        <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
          <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
            <Wifi className="w-5 h-5 mr-2 text-blue-600" />
            Mesh Network Health
          </h3>
          <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
            <div>
              <div className="flex items-center justify-between mb-2">
                <span className="text-sm font-medium text-slate-700">Health Score</span>
                <span className="text-sm text-slate-600">{analysis.meshHealth.healthScore.toFixed(1)}%</span>
              </div>
              <div className="w-full bg-slate-200 rounded-full h-2">
                <div
                  className={`h-2 rounded-full ${analysis.meshHealth.healthScore > 80 ? 'bg-green-500' : analysis.meshHealth.healthScore > 60 ? 'bg-yellow-500' : 'bg-red-500'}`}
                  style={{ width: `${analysis.meshHealth.healthScore}%` }}
                ></div>
              </div>
            </div>
            <div className="grid grid-cols-2 gap-4">
              <div className="text-center">
                <div className="text-lg font-semibold text-slate-900">
                  {analysis.meshHealth.connectedDevices}/{analysis.meshHealth.totalDevices}
                </div>
                <div className="text-xs text-slate-600">Connected</div>
              </div>
              <div className="text-center">
                <div className="text-lg font-semibold text-slate-900">
                  {analysis.meshHealth.rootDevices}
                </div>
                <div className="text-xs text-slate-600">Root Nodes</div>
              </div>
            </div>
          </div>
        </div>

        {/* Latency Analysis */}
        {analysis.latencyAnalysis.totalMeasurements > 0 && (
          <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
            <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
              <Clock className="w-5 h-5 mr-2 text-purple-600" />
              Network Latency Analysis ({analysis.latencyAnalysis.totalMeasurements} measurements)
            </h3>
            <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-4 gap-6">
              <div className="text-center">
                <div className={`text-2xl font-bold ${analysis.latencyAnalysis.averageLatency > 50 ? 'text-red-600' : analysis.latencyAnalysis.averageLatency > 20 ? 'text-orange-600' : 'text-green-600'}`}>
                  {analysis.latencyAnalysis.averageLatency}ms
                </div>
                <div className="text-sm text-slate-600">Average</div>
              </div>
              <div className="text-center">
                <div className={`text-2xl font-bold ${analysis.latencyAnalysis.p95Latency > 150 ? 'text-red-600' : analysis.latencyAnalysis.p95Latency > 50 ? 'text-orange-600' : 'text-green-600'}`}>
                  {analysis.latencyAnalysis.p95Latency}ms
                </div>
                <div className="text-sm text-slate-600">95th Percentile</div>
              </div>
              <div className="text-center">
                <div className={`text-2xl font-bold ${analysis.latencyAnalysis.maxLatency > 300 ? 'text-red-600' : analysis.latencyAnalysis.maxLatency > 150 ? 'text-orange-600' : 'text-green-600'}`}>
                  {analysis.latencyAnalysis.maxLatency}ms
                </div>
                <div className="text-sm text-slate-600">Maximum</div>
              </div>
              <div className="text-center">
                <div className={`text-2xl font-bold ${analysis.latencyAnalysis.highLatencyEvents > 0 ? 'text-red-600' : 'text-green-600'}`}>
                  {analysis.latencyAnalysis.highLatencyEvents}
                </div>
                <div className="text-sm text-slate-600">High Latency (&gt;50ms)</div>
              </div>
            </div>

            {/* Real-time Speech Quality Indicators */}
            <div className="mt-6 p-4 rounded-lg bg-slate-50">
              <h4 className="text-sm font-semibold text-slate-900 mb-2">Real-time Speech Quality Assessment:</h4>
              <div className="grid grid-cols-1 md:grid-cols-2 gap-4 text-sm">
                <div className="flex items-center space-x-2">
                  <div className={`w-3 h-3 rounded-full ${analysis.latencyAnalysis.averageLatency < 20 ? 'bg-green-500' : analysis.latencyAnalysis.averageLatency < 50 ? 'bg-yellow-500' : analysis.latencyAnalysis.averageLatency < 150 ? 'bg-orange-500' : 'bg-red-500'}`}></div>
                  <span className="text-slate-700">
                    {analysis.latencyAnalysis.averageLatency < 20 ? 'Excellent - Imperceptible delays' :
                     analysis.latencyAnalysis.averageLatency < 50 ? 'Good - Barely noticeable' :
                     analysis.latencyAnalysis.averageLatency < 150 ? 'Acceptable - Noticeable but usable' :
                     analysis.latencyAnalysis.averageLatency < 300 ? 'Poor - Annoying delays' :
                     'Unacceptable - Severely impacts conversation'}
                  </span>
                </div>
                <div className="text-slate-600">
                  {((analysis.latencyAnalysis.highLatencyEvents / analysis.latencyAnalysis.totalMeasurements) * 100).toFixed(1)}% of measurements had problematic latency
                </div>
              </div>
            </div>
          </div>
        )}

        {/* Issues */}
        {analysis.issues.length > 0 && (
          <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
            <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
              <AlertTriangle className="w-5 h-5 mr-2 text-orange-600" />
              Issues Detected ({analysis.issues.length})
            </h3>
            <div className="space-y-3">
              {analysis.issues.map((issue, index) => (
                <div key={index} className={`p-4 rounded-lg border ${getSeverityColor(issue.severity)}`}>
                  <div className="flex items-center justify-between mb-2">
                    <div className="flex items-center space-x-2">
                      {getSeverityIcon(issue.severity)}
                      <span className="font-medium">{issue.device}</span>
                      <span className="text-xs px-2 py-1 rounded-full bg-white bg-opacity-50">
                        {issue.severity.toUpperCase()}
                      </span>
                    </div>
                    <span className="text-sm">Count: {issue.count}</span>
                  </div>
                  <p className="text-sm mb-2">{issue.description}</p>
                  <div className="text-xs text-slate-600">
                    First: {new Date(issue.firstOccurrence).toLocaleString()} |
                    Last: {new Date(issue.lastOccurrence).toLocaleString()}
                  </div>
                </div>
              ))}
            </div>
          </div>
        )}

        {/* Error Entries */}
        {analysis.errorEntries && analysis.errorEntries.length > 0 && (
          <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
            <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
              <XCircle className="w-5 h-5 mr-2 text-red-600" />
              Error Log Entries ({analysis.errorEntries.length})
            </h3>
            <div className="space-y-2 max-h-96 overflow-y-auto">
              {analysis.errorEntries.map((entry, index) => (
                <div key={index} className="bg-red-50 border border-red-200 rounded-lg p-3">
                  <div className="flex items-center justify-between mb-1">
                    <div className="flex items-center space-x-2">
                      <span className="text-xs px-2 py-1 bg-red-600 text-white rounded">
                        {entry.level}
                      </span>
                      <span className="text-sm font-medium text-red-800">{entry.device}</span>
                      <span className="text-xs text-red-600">{entry.tag}</span>
                    </div>
                    <span className="text-xs text-red-600">
                      {new Date(entry.timestamp).toLocaleString()}
                    </span>
                  </div>
                  <div className="text-sm text-red-700 font-mono bg-red-100 p-2 rounded border">
                    {entry.message}
                  </div>
                </div>
              ))}
            </div>
          </div>
        )}

        {/* Iteration 2: Circuit Breaker Analysis */}
        {analysis.circuitBreakerAnalysis.totalActivations > 0 && (
          <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
            <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
              <XCircle className="w-5 h-5 mr-2 text-orange-600" />
              Circuit Breaker Analysis
            </h3>
            <div className="grid grid-cols-1 md:grid-cols-3 gap-4 mb-6">
              <div className="text-center p-4 bg-orange-50 rounded-lg border border-orange-200">
                <div className="text-2xl font-bold text-orange-800">{analysis.circuitBreakerAnalysis.totalActivations}</div>
                <div className="text-sm text-orange-600">Total Activations</div>
              </div>
              <div className="text-center p-4 bg-blue-50 rounded-lg border border-blue-200">
                <div className="text-2xl font-bold text-blue-800">{analysis.circuitBreakerAnalysis.recoveryAttempts}</div>
                <div className="text-sm text-blue-600">Recovery Attempts</div>
              </div>
              <div className="text-center p-4 bg-green-50 rounded-lg border border-green-200">
                <div className="text-2xl font-bold text-green-800">{(analysis.circuitBreakerAnalysis.recoverySuccessRate * 100).toFixed(1)}%</div>
                <div className="text-sm text-green-600">Recovery Success Rate</div>
              </div>
            </div>

            {/* Circuit Breaker Events */}
            {analysis.circuitBreakerAnalysis.activations.length > 0 && (
              <div className="mb-4">
                <h4 className="text-md font-medium text-slate-800 mb-2">Recent Circuit Breaker Activations</h4>
                <div className="space-y-2 max-h-48 overflow-y-auto">
                  {analysis.circuitBreakerAnalysis.activations.slice(0, 10).map((activation, index) => (
                    <div key={index} className="bg-orange-50 border border-orange-200 rounded p-3">
                      <div className="flex items-center justify-between">
                        <div className="flex items-center space-x-2">
                          <span className="text-sm font-medium text-orange-800">{activation.device}</span>
                          <span className="text-xs text-orange-600">→ {activation.peerId}</span>
                        </div>
                        <span className="text-xs text-orange-600">
                          {new Date(activation.timestamp).toLocaleString()}
                        </span>
                      </div>
                      <div className="text-xs text-orange-700 mt-1">
                        {activation.consecutiveFailures} consecutive failures
                      </div>
                    </div>
                  ))}
                </div>
              </div>
            )}

            {/* Recovery Events */}
            {analysis.circuitBreakerAnalysis.recoveryEvents.length > 0 && (
              <div>
                <h4 className="text-md font-medium text-slate-800 mb-2">Recovery Attempts</h4>
                <div className="space-y-2 max-h-48 overflow-y-auto">
                  {analysis.circuitBreakerAnalysis.recoveryEvents.slice(0, 10).map((recovery, index) => (
                    <div key={index} className={`border rounded p-3 ${recovery.success ? 'bg-green-50 border-green-200' : 'bg-red-50 border-red-200'}`}>
                      <div className="flex items-center justify-between">
                        <div className="flex items-center space-x-2">
                          <span className={`text-sm font-medium ${recovery.success ? 'text-green-800' : 'text-red-800'}`}>{recovery.device}</span>
                          <span className={`text-xs ${recovery.success ? 'text-green-600' : 'text-red-600'}`}>→ {recovery.peerId}</span>
                          {recovery.success ? (
                            <CheckCircle className="w-4 h-4 text-green-500" />
                          ) : (
                            <XCircle className="w-4 h-4 text-red-500" />
                          )}
                        </div>
                        <span className={`text-xs ${recovery.success ? 'text-green-600' : 'text-red-600'}`}>
                          {new Date(recovery.timestamp).toLocaleString()}
                        </span>
                      </div>
                    </div>
                  ))}
                </div>
              </div>
            )}
          </div>
        )}

        {/* Iteration 2: Message Priority Analysis */}
        <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
          <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
            <Clock className="w-5 h-5 mr-2 text-purple-600" />
            Message Priority Analysis
          </h3>
          <div className="grid grid-cols-1 md:grid-cols-3 gap-4 mb-6">
            {/* Audio Messages */}
            <div className="p-4 bg-red-50 rounded-lg border border-red-200">
              <h4 className="text-sm font-semibold text-red-800 mb-2">Audio Messages (High Priority)</h4>
              <div className="space-y-1 text-sm">
                <div className="flex justify-between">
                  <span className="text-red-700">Attempts:</span>
                  <span className="font-medium text-red-800">{analysis.messagePriorityAnalysis.audioMessages.attempts}</span>
                </div>
                <div className="flex justify-between">
                  <span className="text-red-700">Timeouts:</span>
                  <span className={`font-medium ${analysis.messagePriorityAnalysis.audioMessages.timeouts > 0 ? 'text-red-600' : 'text-red-800'}`}>
                    {analysis.messagePriorityAnalysis.audioMessages.timeouts}
                  </span>
                </div>
                <div className="flex justify-between">
                  <span className="text-red-700">Avg Timeout:</span>
                  <span className="font-medium text-red-800">{analysis.messagePriorityAnalysis.audioMessages.avgTimeout.toFixed(1)}ms</span>
                </div>
              </div>
            </div>

            {/* Heartbeat Messages */}
            <div className="p-4 bg-yellow-50 rounded-lg border border-yellow-200">
              <h4 className="text-sm font-semibold text-yellow-800 mb-2">Heartbeat Messages (Med Priority)</h4>
              <div className="space-y-1 text-sm">
                <div className="flex justify-between">
                  <span className="text-yellow-700">Attempts:</span>
                  <span className="font-medium text-yellow-800">{analysis.messagePriorityAnalysis.heartbeatMessages.attempts}</span>
                </div>
                <div className="flex justify-between">
                  <span className="text-yellow-700">Timeouts:</span>
                  <span className={`font-medium ${analysis.messagePriorityAnalysis.heartbeatMessages.timeouts > 0 ? 'text-yellow-600' : 'text-yellow-800'}`}>
                    {analysis.messagePriorityAnalysis.heartbeatMessages.timeouts}
                  </span>
                </div>
                <div className="flex justify-between">
                  <span className="text-yellow-700">Avg Timeout:</span>
                  <span className="font-medium text-yellow-800">{analysis.messagePriorityAnalysis.heartbeatMessages.avgTimeout.toFixed(1)}ms</span>
                </div>
              </div>
            </div>

            {/* Discovery Messages */}
            <div className="p-4 bg-blue-50 rounded-lg border border-blue-200">
              <h4 className="text-sm font-semibold text-blue-800 mb-2">Discovery Messages (Low Priority)</h4>
              <div className="space-y-1 text-sm">
                <div className="flex justify-between">
                  <span className="text-blue-700">Attempts:</span>
                  <span className="font-medium text-blue-800">{analysis.messagePriorityAnalysis.discoveryMessages.attempts}</span>
                </div>
                <div className="flex justify-between">
                  <span className="text-blue-700">Timeouts:</span>
                  <span className={`font-medium ${analysis.messagePriorityAnalysis.discoveryMessages.timeouts > 0 ? 'text-blue-600' : 'text-blue-800'}`}>
                    {analysis.messagePriorityAnalysis.discoveryMessages.timeouts}
                  </span>
                </div>
                <div className="flex justify-between">
                  <span className="text-blue-700">Avg Timeout:</span>
                  <span className="font-medium text-blue-800">{analysis.messagePriorityAnalysis.discoveryMessages.avgTimeout.toFixed(1)}ms</span>
                </div>
              </div>
            </div>
          </div>

          {/* Priority Effectiveness and Congestion */}
          <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
            <div className="p-4 bg-slate-50 rounded-lg">
              <h4 className="text-sm font-semibold text-slate-800 mb-2">Priority System Effectiveness</h4>
              <div className="flex items-center space-x-2">
                <div className="w-full bg-slate-200 rounded-full h-3">
                  <div
                    className={`h-3 rounded-full ${analysis.messagePriorityAnalysis.priorityEffectiveness > 0.8 ? 'bg-green-500' : analysis.messagePriorityAnalysis.priorityEffectiveness > 0.6 ? 'bg-yellow-500' : 'bg-red-500'}`}
                    style={{ width: `${analysis.messagePriorityAnalysis.priorityEffectiveness * 100}%` }}
                  ></div>
                </div>
                <span className="text-sm font-medium text-slate-700">{(analysis.messagePriorityAnalysis.priorityEffectiveness * 100).toFixed(1)}%</span>
              </div>
            </div>

            <div className="p-4 bg-slate-50 rounded-lg">
              <h4 className="text-sm font-semibold text-slate-800 mb-2">Network Congestion Events</h4>
              <div className={`text-2xl font-bold ${analysis.messagePriorityAnalysis.congestionEvents > 10 ? 'text-red-600' : analysis.messagePriorityAnalysis.congestionEvents > 5 ? 'text-orange-600' : 'text-green-600'}`}>
                {analysis.messagePriorityAnalysis.congestionEvents}
              </div>
            </div>
          </div>

          {/* Explanatory note for priority effectiveness vs congestion events */}
          <div className="mt-4 p-3 bg-blue-50 rounded-lg border border-blue-200">
            <div className="flex items-start space-x-2">
              <div className="text-blue-600 mt-0.5">
                <svg className="w-4 h-4" fill="currentColor" viewBox="0 0 20 20">
                  <path fillRule="evenodd" d="M18 10a8 8 0 11-16 0 8 8 0 0116 0zm-7-4a1 1 0 11-2 0 1 1 0 012 0zM9 9a1 1 0 000 2v3a1 1 0 001 1h1a1 1 0 100-2v-3a1 1 0 00-1-1H9z" clipRule="evenodd" />
                </svg>
              </div>
              <div className="text-sm text-blue-800">
                <p className="font-medium">Understanding Priority Effectiveness vs Congestion Events:</p>
                <p className="mt-1">
                  Priority effectiveness measures successful message delivery vs timeouts (higher priority messages have lower timeout rates),
                  while congestion events count ESP_ERR_ESPNOW_NO_MEM error clusters ({analysis.messagePriorityAnalysis.congestionEvents} congestion periods from memory pressure).
                  A system can have good priority handling while still experiencing underlying memory/network congestion.
                </p>
              </div>
            </div>
          </div>
        </div>

        {/* Iteration 2: Peer Health Analysis */}
        <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
          <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
            <Users className="w-5 h-5 mr-2 text-green-600" />
            Peer Health Analysis
          </h3>
          <div className="grid grid-cols-1 md:grid-cols-4 gap-4 mb-6">
            <div className="text-center p-4 bg-green-50 rounded-lg border border-green-200">
              <div className="text-2xl font-bold text-green-800">{analysis.peerHealthAnalysis.healthyPeers}</div>
              <div className="text-sm text-green-600">Healthy Peers</div>
            </div>
            <div className="text-center p-4 bg-yellow-50 rounded-lg border border-yellow-200">
              <div className="text-2xl font-bold text-yellow-800">{analysis.peerHealthAnalysis.degradedPeers}</div>
              <div className="text-sm text-yellow-600">Degraded Peers</div>
            </div>
            <div className="text-center p-4 bg-red-50 rounded-lg border border-red-200">
              <div className="text-2xl font-bold text-red-800">{analysis.peerHealthAnalysis.failedPeers}</div>
              <div className="text-sm text-red-600">Failed Peers</div>
            </div>
            <div className="text-center p-4 bg-blue-50 rounded-lg border border-blue-200">
              <div className="text-2xl font-bold text-blue-800">{analysis.peerHealthAnalysis.avgHealthScore.toFixed(1)}</div>
              <div className="text-sm text-blue-600">Avg Health Score</div>
            </div>
          </div>

          {/* Health Distribution */}
          {analysis.peerHealthAnalysis.healthDistribution.length > 0 && (
            <div>
              <h4 className="text-md font-medium text-slate-800 mb-3">Peer Health Distribution</h4>
              <div className="overflow-x-auto">
                <table className="min-w-full">
                  <thead className="bg-slate-50">
                    <tr>
                      <th className="px-3 py-2 text-left text-xs font-medium text-slate-500 uppercase">Device</th>
                      <th className="px-3 py-2 text-left text-xs font-medium text-slate-500 uppercase">Peer ID</th>
                      <th className="px-3 py-2 text-left text-xs font-medium text-slate-500 uppercase">Health Score</th>
                      <th className="px-3 py-2 text-left text-xs font-medium text-slate-500 uppercase">Status</th>
                    </tr>
                  </thead>
                  <tbody className="divide-y divide-slate-200">
                    {analysis.peerHealthAnalysis.healthDistribution.map((peer, index) => (
                      <tr key={index} className="hover:bg-slate-50">
                        <td className="px-3 py-2 text-sm font-medium text-slate-900">{peer.device}</td>
                        <td className="px-3 py-2 text-sm text-slate-600 font-mono">{peer.peerId}</td>
                        <td className="px-3 py-2 text-sm">
                          <div className="flex items-center space-x-2">
                            <div className="w-16 bg-slate-200 rounded-full h-2">
                              <div
                                className={`h-2 rounded-full ${peer.score > 0.8 ? 'bg-green-500' : peer.score > 0.6 ? 'bg-yellow-500' : 'bg-red-500'}`}
                                style={{ width: `${peer.score * 100}%` }}
                              ></div>
                            </div>
                            <span className="text-xs text-slate-600">{(peer.score * 100).toFixed(0)}%</span>
                          </div>
                        </td>
                        <td className="px-3 py-2 text-sm">
                          <span className={`px-2 py-1 text-xs rounded-full ${
                            peer.status === 'healthy' ? 'bg-green-100 text-green-800' :
                            peer.status === 'degraded' ? 'bg-yellow-100 text-yellow-800' :
                            'bg-red-100 text-red-800'
                          }`}>
                            {peer.status}
                          </span>
                        </td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
            </div>
          )}
        </div>

        {/* Device Statistics */}
        <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
          <h3 className="text-lg font-semibold text-slate-900 mb-4 flex items-center">
            <Users className="w-5 h-5 mr-2 text-blue-600" />
            Device Statistics
          </h3>
          <div className="overflow-x-auto">
            <table className="min-w-full">
              <thead className="bg-slate-50">
                <tr>
                  <th className="px-4 py-3 text-left text-xs font-medium text-slate-500 uppercase">Device</th>
                  <th className="px-4 py-3 text-left text-xs font-medium text-slate-500 uppercase">Role</th>
                  <th className="px-4 py-3 text-left text-xs font-medium text-slate-500 uppercase">Layer</th>
                  <th className="px-4 py-3 text-left text-xs font-medium text-slate-500 uppercase">Logs</th>
                  <th className="px-4 py-3 text-left text-xs font-medium text-slate-500 uppercase">Errors</th>
                  <th className="px-4 py-3 text-left text-xs font-medium text-slate-500 uppercase">Reboots</th>
                  <th className="px-4 py-3 text-left text-xs font-medium text-slate-500 uppercase">Messages</th>
                  <th className="px-4 py-3 text-left text-xs font-medium text-slate-500 uppercase">Status</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-200">
                {analysis.devices.map((device, index) => (
                  <tr key={index} className="hover:bg-slate-50">
                    <td className="px-4 py-3 text-sm font-medium text-slate-900">{device.name}</td>
                    <td className="px-4 py-3 text-sm">
                      <span className={`px-2 py-1 text-xs rounded-full ${
                        device.role === 'root' ? 'bg-blue-100 text-blue-800' :
                        device.role === 'child' ? 'bg-green-100 text-green-800' :
                        'bg-gray-100 text-gray-800'
                      }`}>
                        {device.role}
                      </span>
                    </td>
                    <td className="px-4 py-3 text-sm text-slate-600">{device.layer}</td>
                    <td className="px-4 py-3 text-sm text-slate-600">{device.totalLogs.toLocaleString()}</td>
                    <td className="px-4 py-3 text-sm text-slate-600">
                      {device.errors > 0 ? (
                        <span className="text-red-600 font-medium">{device.errors}</span>
                      ) : (
                        device.errors
                      )}
                    </td>
                    <td className="px-4 py-3 text-sm text-slate-600">
                      {device.reboots > 0 ? (
                        <span className="text-orange-600 font-medium">{device.reboots}</span>
                      ) : (
                        device.reboots
                      )}
                    </td>
                    <td className="px-4 py-3 text-sm text-slate-600">
                      ↑{device.messagesSent} ↓{device.messagesReceived}
                    </td>
                    <td className="px-4 py-3 text-sm">
                      {device.connected ? (
                        <CheckCircle className="w-4 h-4 text-green-500" />
                      ) : (
                        <XCircle className="w-4 h-4 text-red-500" />
                      )}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </div>
      </div>
    </div>
  );
};

export default CaptureAnalysisPage;