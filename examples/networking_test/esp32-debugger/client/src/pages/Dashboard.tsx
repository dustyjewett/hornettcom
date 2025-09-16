import { useState } from 'react';
import { useSocket } from '../contexts/SocketContext';
import DeviceCard from '../components/DeviceCard';
import LogViewer from '../components/LogViewer';
import { Play, Square, Wifi, WifiOff, Search, Scroll } from 'lucide-react';

const Dashboard = () => {
  const { devices, recentLogs, isConnected } = useSocket();
  const [isCapturing, setIsCapturing] = useState(false);
  const [currentCaptureId, setCurrentCaptureId] = useState<string | null>(null);

  const handleStartCapture = async () => {
    try {
      const response = await fetch('http://localhost:3001/api/captures/start', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          name: `Capture ${new Date().toLocaleString()}`,
          duration: undefined // Indefinite capture
        })
      });

      if (response.ok) {
        const result = await response.json();
        setCurrentCaptureId(result.captureId);
        setIsCapturing(true);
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
        console.log('✅ Capture stopped');
      }
    } catch (error) {
      console.error('❌ Failed to stop capture:', error);
    }
  };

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

          <div className="flex items-center space-x-6">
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

            {devices.length === 0 ? (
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