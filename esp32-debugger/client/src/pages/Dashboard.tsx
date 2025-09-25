import { useState, useEffect } from 'react';
import { useSocket } from '../contexts/SocketContext';
import DeviceCard from '../components/DeviceCard';
import LogViewer from '../components/LogViewer';
import { Play, Square, Wifi, WifiOff, Search, Scroll, Power, PowerOff, RotateCcw, ChevronDown } from 'lucide-react';

const Dashboard = () => {
  const { devices, recentLogs, isConnected, isMonitoring, socket } = useSocket();
  const [isCapturing, setIsCapturing] = useState(false);
  const [currentCaptureId, setCurrentCaptureId] = useState<string | null>(null);
  const [captureDuration, setCaptureDuration] = useState<number>(0); // 0 = indefinite
  const [showDurationDropdown, setShowDurationDropdown] = useState(false);
  const [isResetting, setIsResetting] = useState(false);
  const [resetStatus, setResetStatus] = useState<{message: string; type: 'success' | 'error' | 'info'} | null>(null);
  const [captureStartTime, setCaptureStartTime] = useState<number | null>(null);
  const [captureTimeRemaining, setCaptureTimeRemaining] = useState<number | null>(null);

  // Duration options in milliseconds
  const durationOptions = [
    { label: 'Until stopped', value: 0 },
    { label: '10 seconds', value: 10 * 1000 },
    { label: '1 minute', value: 60 * 1000 },
    { label: '5 minutes', value: 5 * 60 * 1000 },
    { label: '1 hour', value: 60 * 60 * 1000 }
  ];

  const formatDuration = (ms: number) => {
    if (ms === 0) return 'Until stopped';
    if (ms < 60000) return `${ms / 1000}s`;
    if (ms < 3600000) return `${ms / 60000}m`;
    return `${ms / 3600000}h`;
  };

  const formatTimeRemaining = (ms: number) => {
    if (ms <= 0) return '0:00';
    const minutes = Math.floor(ms / 60000);
    const seconds = Math.floor((ms % 60000) / 1000);
    return `${minutes}:${seconds.toString().padStart(2, '0')}`;
  };

  const handleStartCapture = async () => {
    try {
      const durationLabel = durationOptions.find(opt => opt.value === captureDuration)?.label || 'Custom';
      const response = await fetch('http://localhost:3001/api/captures/start', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          name: `Capture ${new Date().toLocaleString()} - ${durationLabel}`,
          duration: captureDuration || undefined
        })
      });

      if (response.ok) {
        const result = await response.json();
        setCurrentCaptureId(result.captureId);
        setIsCapturing(true);
        setShowDurationDropdown(false);

        // Initialize countdown timer for timed captures
        if (captureDuration > 0) {
          setCaptureStartTime(Date.now());
          setCaptureTimeRemaining(captureDuration);
        } else {
          setCaptureStartTime(null);
          setCaptureTimeRemaining(null);
        }

        console.log('✅ Capture started:', result.captureId);
      }
    } catch (error) {
      console.error('❌ Failed to start capture:', error);
    }
  };

  const handleStopCapture = async () => {
    if (!currentCaptureId) return;

    try {
      const response = await fetch(`http://localhost:3001/api/captures/${currentCaptureId}/stop`, {
        method: 'POST'
      });

      if (response.ok) {
        setIsCapturing(false);
        setCurrentCaptureId(null);
        setCaptureStartTime(null);
        setCaptureTimeRemaining(null);
        console.log('✅ Capture stopped');
      }
    } catch (error) {
      console.error('❌ Failed to stop capture:', error);
    }
  };

  const handleToggleMonitoring = async () => {
    try {
      const endpoint = isMonitoring ? 'stop' : 'start';
      const response = await fetch(`http://localhost:3001/api/monitoring/${endpoint}`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' }
      });

      if (response.ok) {
        const result = await response.json();
        console.log(`✅ Monitoring ${endpoint === 'start' ? 'started' : 'stopped'}:`, result.isMonitoring);
      }
    } catch (error) {
      console.error('❌ Failed to toggle monitoring:', error);
    }
  };

  const handleManualReset = async () => {
    if (isResetting) return;

    setIsResetting(true);
    setResetStatus({ message: 'Resetting ESP32 devices...', type: 'info' });

    try {
      const response = await fetch('http://localhost:3001/api/devices/reset', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' }
      });

      if (response.ok) {
        const result = await response.json();
        setResetStatus({
          message: result.message,
          type: 'success'
        });
        console.log('✅ Manual reset completed:', result);
      } else {
        const error = await response.json();
        setResetStatus({
          message: `Reset failed: ${error.details || 'Unknown error'}`,
          type: 'error'
        });
      }
    } catch (error) {
      console.error('❌ Failed to reset devices:', error);
      setResetStatus({
        message: 'Failed to reset devices: Network error',
        type: 'error'
      });
    } finally {
      setIsResetting(false);
      // Clear status message after 5 seconds
      setTimeout(() => setResetStatus(null), 5000);
    }
  };

  // Countdown timer effect
  useEffect(() => {
    let intervalId: NodeJS.Timeout | null = null;

    if (isCapturing && captureStartTime && captureTimeRemaining !== null && captureTimeRemaining > 0) {
      intervalId = setInterval(() => {
        const elapsed = Date.now() - captureStartTime;
        const remaining = Math.max(0, captureDuration - elapsed);
        setCaptureTimeRemaining(remaining);

        // Auto-stop when countdown reaches zero
        if (remaining <= 0) {
          setIsCapturing(false);
          setCurrentCaptureId(null);
          setCaptureStartTime(null);
          setCaptureTimeRemaining(null);
        }
      }, 1000);
    }

    return () => {
      if (intervalId) {
        clearInterval(intervalId);
      }
    };
  }, [isCapturing, captureStartTime, captureTimeRemaining, captureDuration]);

  // Check capture status on component mount
  useEffect(() => {
    const checkCaptureStatus = async () => {
      try {
        const response = await fetch('http://localhost:3001/api/captures/status');
        if (response.ok) {
          const status = await response.json();
          if (status.isCapturing) {
            setIsCapturing(true);
            setCurrentCaptureId(status.captureId);
          }
        }
      } catch (error) {
        console.error('Failed to check capture status:', error);
      }
    };

    checkCaptureStatus();
  }, []);

  // Listen for socket events related to device resets and captures
  useEffect(() => {
    if (!socket) return;

    const handleDeviceReset = (data: { device: string; success: boolean; error?: string }) => {
      console.log(`🔄 Device reset event:`, data);
    };

    const handleResetSummary = (data: { total: number; successful: number; failed: number; skipped: number }) => {
      console.log(`🔄 Reset summary:`, data);
    };

    const handleCaptureStarted = (data: { captureId: string; name: string; durationMs?: number }) => {
      console.log('📊 Capture started via socket:', data);
      setIsCapturing(true);
      setCurrentCaptureId(data.captureId);

      // Initialize countdown if duration is specified
      if (data.durationMs && data.durationMs > 0) {
        setCaptureStartTime(Date.now());
        setCaptureTimeRemaining(data.durationMs);
        setCaptureDuration(data.durationMs);
      } else {
        setCaptureStartTime(null);
        setCaptureTimeRemaining(null);
      }
    };

    const handleCaptureStopped = (data: { captureId: string; reason?: string }) => {
      console.log('📊 Capture stopped via socket:', data);
      setIsCapturing(false);
      setCurrentCaptureId(null);
      setCaptureStartTime(null);
      setCaptureTimeRemaining(null);
    };

    socket.on('device-reset', handleDeviceReset);
    socket.on('device-reset-summary', handleResetSummary);
    socket.on('capture-started', handleCaptureStarted);
    socket.on('capture-stopped', handleCaptureStopped);

    return () => {
      socket.off('device-reset', handleDeviceReset);
      socket.off('device-reset-summary', handleResetSummary);
      socket.off('capture-started', handleCaptureStarted);
      socket.off('capture-stopped', handleCaptureStopped);
    };
  }, [socket]);

  // Close dropdown when clicking outside
  useEffect(() => {
    const handleClickOutside = () => {
      if (showDurationDropdown) {
        setShowDurationDropdown(false);
      }
    };

    document.addEventListener('click', handleClickOutside);
    return () => document.removeEventListener('click', handleClickOutside);
  }, [showDurationDropdown]);

  return (
    <div className="flex flex-col h-full bg-slate-50">
      {/* Header */}
      <div className="bg-white shadow-sm border-b border-slate-200 p-6">
        <div className="flex justify-between items-center">
          <div>
            <h2 className="text-3xl font-bold text-slate-900">Real-Time Dashboard</h2>
            <p className="text-slate-600 mt-2">
              Monitor ESP32 devices and mesh network status
            </p>
          </div>

          <div className="flex items-center space-x-4">
            <div className="flex items-center bg-slate-100 px-4 py-2 rounded-full">
              {isConnected ? (
                <Wifi className="w-4 h-4 mr-2 text-green-600" />
              ) : (
                <WifiOff className="w-4 h-4 mr-2 text-red-600" />
              )}
              <span className="text-sm font-medium text-slate-700">
                {isConnected ? 'Connected' : 'Disconnected'}
              </span>
            </div>

            <button
              onClick={handleToggleMonitoring}
              className={`flex items-center px-4 py-2 rounded-lg font-medium text-sm transition-all duration-200 shadow-sm ${
                isMonitoring
                  ? 'bg-green-600 text-white hover:bg-green-700 hover:shadow-md'
                  : 'bg-gray-600 text-white hover:bg-gray-700 hover:shadow-md'
              }`}
              title={isMonitoring ? 'Stop serial monitoring (allows device flashing)' : 'Start serial monitoring'}
            >
              {isMonitoring ? (
                <>
                  <Power className="w-4 h-4 mr-2" />
                  Stop Monitor
                </>
              ) : (
                <>
                  <PowerOff className="w-4 h-4 mr-2" />
                  Start Monitor
                </>
              )}
            </button>

            <button
              onClick={handleManualReset}
              disabled={isResetting || !isMonitoring || devices.length === 0}
              className={`flex items-center px-4 py-2 rounded-lg font-medium text-sm transition-all duration-200 shadow-sm ${
                isResetting || !isMonitoring || devices.length === 0
                  ? 'bg-gray-300 text-gray-500 cursor-not-allowed'
                  : 'bg-orange-600 text-white hover:bg-orange-700 hover:shadow-md'
              }`}
              title={
                !isMonitoring ? 'Start monitoring to reset devices' :
                devices.length === 0 ? 'No devices connected' :
                'Reset all connected ESP32 devices'
              }
            >
              <RotateCcw className={`w-4 h-4 mr-2 ${isResetting ? 'animate-spin' : ''}`} />
              {isResetting ? 'Resetting...' : 'Reset Devices'}
            </button>

            {/* Capture Duration Selector */}
            {!isCapturing && (
              <div className="relative" onClick={(e) => e.stopPropagation()}>
                <button
                  onClick={() => setShowDurationDropdown(!showDurationDropdown)}
                  className="flex items-center px-4 py-2 rounded-lg font-medium text-sm transition-all duration-200 shadow-sm bg-slate-600 text-white hover:bg-slate-700 hover:shadow-md border-r border-slate-500"
                >
                  <span className="mr-2">{formatDuration(captureDuration)}</span>
                  <ChevronDown className={`w-4 h-4 transition-transform ${
                    showDurationDropdown ? 'rotate-180' : ''
                  }`} />
                </button>

                {showDurationDropdown && (
                  <div className="absolute top-full mt-1 right-0 bg-white border border-slate-200 rounded-lg shadow-lg z-50 min-w-40">
                    {durationOptions.map((option) => (
                      <button
                        key={option.value}
                        onClick={() => {
                          setCaptureDuration(option.value);
                          setShowDurationDropdown(false);
                        }}
                        className={`w-full text-left px-4 py-2 text-sm hover:bg-slate-50 first:rounded-t-lg last:rounded-b-lg ${
                          captureDuration === option.value ? 'bg-blue-50 text-blue-700' : 'text-slate-700'
                        }`}
                      >
                        {option.label}
                      </button>
                    ))}
                  </div>
                )}
              </div>
            )}

            <div className="flex items-center space-x-3">
              {/* Capture Status Display */}
              {isCapturing && (
                <div className={`flex items-center px-4 py-2 rounded-lg border ${
                  captureTimeRemaining !== null && captureTimeRemaining > 0
                    ? 'bg-orange-100 border-orange-200'
                    : 'bg-green-100 border-green-200'
                }`}>
                  <div className="flex items-center space-x-2">
                    <div className={`w-2 h-2 rounded-full animate-pulse ${
                      captureTimeRemaining !== null && captureTimeRemaining > 0
                        ? 'bg-orange-500'
                        : 'bg-green-500'
                    }`}></div>
                    <span className={`font-mono font-medium text-sm ${
                      captureTimeRemaining !== null && captureTimeRemaining > 0
                        ? 'text-orange-800'
                        : 'text-green-800'
                    }`}>
                      {captureTimeRemaining !== null && captureTimeRemaining > 0
                        ? formatTimeRemaining(captureTimeRemaining)
                        : 'Recording...'
                      }
                    </span>
                  </div>
                </div>
              )}

              <button
                onClick={isCapturing ? handleStopCapture : handleStartCapture}
                className={`flex items-center px-6 py-3 rounded-lg font-medium text-sm transition-all duration-200 shadow-sm ${
                  isCapturing
                    ? 'bg-red-600 text-white hover:bg-red-700 hover:shadow-md'
                    : 'bg-blue-600 text-white hover:bg-blue-700 hover:shadow-md'
                }`}
              >
                {isCapturing ? (
                  <>
                    <Square className="w-4 h-4 mr-2" />
                    Stop Capture
                  </>
                ) : (
                  <>
                    <Play className="w-4 h-4 mr-2" />
                    Start Capture
                  </>
                )}
              </button>
            </div>
          </div>
        </div>
      </div>

      {/* Reset Status Message */}
      {resetStatus && (
        <div className={`mx-6 mt-4 p-4 rounded-lg border ${
          resetStatus.type === 'success' ? 'bg-green-50 border-green-200 text-green-800' :
          resetStatus.type === 'error' ? 'bg-red-50 border-red-200 text-red-800' :
          'bg-blue-50 border-blue-200 text-blue-800'
        }`}>
          <div className="flex items-center">
            <RotateCcw className="w-4 h-4 mr-2" />
            <span className="font-medium">{resetStatus.message}</span>
          </div>
        </div>
      )}

      {/* Main Content */}
      <div className="flex-1 p-6 overflow-hidden">
        <div className="grid grid-cols-1 lg:grid-cols-2 gap-6 h-full">
          {/* Device Status */}
          <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
            <div className="flex items-center mb-6">
              <div className="p-2 bg-blue-50 rounded-lg mr-3">
                <Search className="w-5 h-5 text-blue-600" />
              </div>
              <div>
                <h3 className="text-lg font-semibold text-slate-900">
                  Device Status
                </h3>
                <p className="text-sm text-slate-500">
                  {devices.length} device{devices.length !== 1 ? 's' : ''} detected
                </p>
              </div>
            </div>

            {!isMonitoring ? (
              <div className="text-center py-12">
                <div className="p-4 bg-yellow-100 rounded-full w-16 h-16 mx-auto mb-4 flex items-center justify-center">
                  <PowerOff className="w-8 h-8 text-yellow-600" />
                </div>
                <h4 className="text-lg font-medium text-slate-900 mb-2">Monitoring Disabled</h4>
                <p className="text-slate-500 text-sm">
                  Serial monitoring is stopped - safe to flash devices
                </p>
              </div>
            ) : devices.length === 0 ? (
              <div className="text-center py-12">
                <div className="p-4 bg-slate-100 rounded-full w-16 h-16 mx-auto mb-4 flex items-center justify-center">
                  <Search className="w-8 h-8 text-slate-400" />
                </div>
                <h4 className="text-lg font-medium text-slate-900 mb-2">No devices detected</h4>
                <p className="text-slate-500 text-sm">
                  Connect ESP32 devices via USB to begin monitoring
                </p>
              </div>
            ) : (
              <div className="space-y-4 max-h-96 overflow-y-auto">
                {devices.map(device => (
                  <DeviceCard key={device.path} device={device} />
                ))}
              </div>
            )}
          </div>

          {/* Recent Logs */}
          <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
            <div className="flex items-center mb-6">
              <div className="p-2 bg-green-50 rounded-lg mr-3">
                <Scroll className="w-5 h-5 text-green-600" />
              </div>
              <div>
                <h3 className="text-lg font-semibold text-slate-900">
                  Live Logs
                </h3>
                <p className="text-sm text-slate-500">
                  {recentLogs.length} recent message{recentLogs.length !== 1 ? 's' : ''}
                </p>
              </div>
            </div>
            <LogViewer logs={recentLogs} maxHeight="24rem" />
          </div>
        </div>
      </div>
    </div>
  );
};

export default Dashboard;