import { useState, useEffect } from 'react';
import { useParams } from 'react-router-dom';
import LogViewer from '../components/LogViewer';
import { FileText, Download, BarChart3, Calendar, Clock, Database } from 'lucide-react';

interface LogEntry {
  timestamp: Date;
  device: string;
  line: string;
  level: string;
  tag: string;
  message: string;
}

interface Capture {
  id: string;
  name: string;
  startTime: string;
  endTime: string | null;
  status: 'active' | 'completed' | 'error';
  logCount: number;
  filePath: string;
  metadataPath: string;
}

const CaptureDetailPage = () => {
  const { id } = useParams<{ id: string }>();
  const [loading, setLoading] = useState(true);
  const [capture, setCapture] = useState<Capture | null>(null);
  const [logs, setLogs] = useState<LogEntry[]>([]);
  const [logPage, setLogPage] = useState(0);
  const [loadingLogs, setLoadingLogs] = useState(false);

  useEffect(() => {
    if (id) {
      fetchCaptureDetails(id);
      fetchCaptureLogs(id, 0);
    }
  }, [id]);

  const fetchCaptureDetails = async (captureId: string) => {
    try {
      const response = await fetch(`http://localhost:3001/api/captures/${captureId}`);
      const data = await response.json();
      setCapture(data);
    } catch (error) {
      console.error('Failed to fetch capture details:', error);
    } finally {
      setLoading(false);
    }
  };

  const fetchCaptureLogs = async (captureId: string, page: number) => {
    try {
      setLoadingLogs(true);
      const response = await fetch(`http://localhost:3001/api/captures/${captureId}/logs?page=${page}&limit=100`);
      const data = await response.json();

      // Convert timestamp strings to Date objects
      const logsWithDates = data.logs.map((log: any) => ({
        ...log,
        timestamp: new Date(log.timestamp)
      }));

      if (page === 0) {
        setLogs(logsWithDates);
      } else {
        setLogs(prevLogs => [...prevLogs, ...logsWithDates]);
      }
      setLogPage(page);
    } catch (error) {
      console.error('Failed to fetch capture logs:', error);
    } finally {
      setLoadingLogs(false);
    }
  };

  const loadMoreLogs = () => {
    if (id && !loadingLogs) {
      fetchCaptureLogs(id, logPage + 1);
    }
  };

  const downloadLogs = async () => {
    if (!id) return;

    try {
      const response = await fetch(`http://localhost:3001/api/captures/${id}/download`);
      if (response.ok) {
        const blob = await response.blob();
        const url = window.URL.createObjectURL(blob);
        const a = document.createElement('a');
        a.href = url;
        a.download = `capture-${id}-logs.jsonl`;
        document.body.appendChild(a);
        a.click();
        window.URL.revokeObjectURL(url);
        document.body.removeChild(a);
      }
    } catch (error) {
      console.error('Failed to download logs:', error);
    }
  };

  const formatDuration = (start: string, end: string | null) => {
    if (!end) return 'Active';
    const duration = new Date(end).getTime() - new Date(start).getTime();
    const minutes = Math.floor(duration / 60000);
    const seconds = Math.floor((duration % 60000) / 1000);
    return `${minutes}m ${seconds}s`;
  };

  const getStatusColor = (status: string) => {
    switch (status) {
      case 'active': return 'bg-green-100 text-green-800';
      case 'completed': return 'bg-blue-100 text-blue-800';
      case 'error': return 'bg-red-100 text-red-800';
      default: return 'bg-gray-100 text-gray-800';
    }
  };

  if (loading) {
    return (
      <div className="flex items-center justify-center h-full">
        <div className="text-gray-500">Loading capture details...</div>
      </div>
    );
  }

  if (!capture) {
    return (
      <div className="flex items-center justify-center h-full">
        <div className="text-center">
          <div className="text-4xl mb-4">❌</div>
          <div className="text-gray-500">Capture not found</div>
        </div>
      </div>
    );
  }

  return (
    <div className="flex flex-col h-full bg-slate-50">
      <div className="bg-white shadow-sm border-b border-slate-200 p-6">
        <div className="flex items-center justify-between">
          <div className="flex items-center space-x-3">
            <div className="p-2 bg-blue-50 rounded-lg">
              <FileText className="w-6 h-6 text-blue-600" />
            </div>
            <div>
              <h2 className="text-3xl font-bold text-slate-900">{capture.name}</h2>
              <p className="text-slate-600 mt-1">
                Capture details and log viewer
              </p>
            </div>
          </div>

          <div className="flex items-center space-x-3">
            {capture.status === 'completed' && (
              <button
                onClick={() => window.location.href = `/captures/${capture.id}/analysis`}
                className="flex items-center px-4 py-2 bg-green-600 text-white rounded-lg hover:bg-green-700 transition-colors"
              >
                <BarChart3 className="w-4 h-4 mr-2" />
                Analyze
              </button>
            )}

            <button
              onClick={downloadLogs}
              className="flex items-center px-4 py-2 bg-blue-600 text-white rounded-lg hover:bg-blue-700 transition-colors"
            >
              <Download className="w-4 h-4 mr-2" />
              Download
            </button>
          </div>
        </div>
      </div>

      <div className="flex-1 overflow-y-auto">
        <div className="p-6 space-y-6">
          {/* Capture Info Cards */}
          <div className="grid grid-cols-1 md:grid-cols-4 gap-4">
            <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-4">
              <div className="flex items-center">
                <div className="p-2 bg-slate-100 rounded-lg mr-3">
                  <Database className="w-5 h-5 text-slate-600" />
                </div>
                <div>
                  <div className="text-2xl font-bold text-slate-900">{capture.logCount.toLocaleString()}</div>
                  <div className="text-sm text-slate-600">Log Entries</div>
                </div>
              </div>
            </div>

            <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-4">
              <div className="flex items-center">
                <div className="p-2 bg-slate-100 rounded-lg mr-3">
                  <Clock className="w-5 h-5 text-slate-600" />
                </div>
                <div>
                  <div className="text-2xl font-bold text-slate-900">
                    {formatDuration(capture.startTime, capture.endTime)}
                  </div>
                  <div className="text-sm text-slate-600">Duration</div>
                </div>
              </div>
            </div>

            <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-4">
              <div className="flex items-center">
                <div className="p-2 bg-slate-100 rounded-lg mr-3">
                  <Calendar className="w-5 h-5 text-slate-600" />
                </div>
                <div>
                  <div className="text-sm font-medium text-slate-900">
                    {new Date(capture.startTime).toLocaleDateString()}
                  </div>
                  <div className="text-sm text-slate-600">Start Date</div>
                </div>
              </div>
            </div>

            <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-4">
              <div className="flex items-center">
                <span className={`inline-flex px-3 py-1 text-sm font-semibold rounded-full ${getStatusColor(capture.status)}`}>
                  {capture.status}
                </span>
              </div>
            </div>
          </div>

          {/* Detailed Info */}
          <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
            <h3 className="text-lg font-semibold text-slate-900 mb-4">Capture Information</h3>

            <dl className="grid grid-cols-1 gap-x-6 gap-y-4 sm:grid-cols-2">
              <div>
                <dt className="text-sm font-medium text-slate-500">Start Time</dt>
                <dd className="mt-1 text-sm text-slate-900">
                  {new Date(capture.startTime).toLocaleString()}
                </dd>
              </div>

              <div>
                <dt className="text-sm font-medium text-slate-500">End Time</dt>
                <dd className="mt-1 text-sm text-slate-900">
                  {capture.endTime ? new Date(capture.endTime).toLocaleString() : 'Still active'}
                </dd>
              </div>

              <div>
                <dt className="text-sm font-medium text-slate-500">Capture ID</dt>
                <dd className="mt-1 text-sm font-mono text-slate-900">{capture.id}</dd>
              </div>

              <div>
                <dt className="text-sm font-medium text-slate-500">File Path</dt>
                <dd className="mt-1 text-sm font-mono text-slate-900">{capture.filePath}</dd>
              </div>
            </dl>
          </div>

          {/* Logs Viewer */}
          <div className="bg-white rounded-xl shadow-sm border border-slate-200 p-6">
            <div className="flex items-center justify-between mb-4">
              <h3 className="text-lg font-semibold text-slate-900">
                Capture Logs ({logs.length} of {capture.logCount.toLocaleString()})
              </h3>

              {logs.length < capture.logCount && (
                <button
                  onClick={loadMoreLogs}
                  disabled={loadingLogs}
                  className="px-4 py-2 text-sm bg-blue-600 text-white rounded-lg hover:bg-blue-700 disabled:opacity-50"
                >
                  {loadingLogs ? 'Loading...' : 'Load More'}
                </button>
              )}
            </div>

            <div style={{ height: '600px' }}>
              <LogViewer logs={logs} maxHeight="600px" />
            </div>
          </div>
        </div>
      </div>
    </div>
  );
};

export default CaptureDetailPage;