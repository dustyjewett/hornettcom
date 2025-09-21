import { useEffect, useRef } from 'react';
import { Terminal, ScrollText } from 'lucide-react';

interface LogEntry {
  timestamp: Date;
  device: string;
  line: string;
  level: string;
  tag: string;
  message: string;
}

interface LogViewerProps {
  logs: LogEntry[];
  maxHeight?: string;
}

const LogViewer: React.FC<LogViewerProps> = ({ logs, maxHeight = '32rem' }) => {
  const scrollRef = useRef<HTMLDivElement>(null);

  useEffect(() => {
    // Auto-scroll to bottom when new logs arrive
    if (scrollRef.current) {
      scrollRef.current.scrollTop = scrollRef.current.scrollHeight;
    }
  }, [logs]);

  const formatTime = (timestamp: Date) => {
    return new Date(timestamp).toLocaleTimeString('en-US', {
      hour12: false,
      hour: '2-digit',
      minute: '2-digit',
      second: '2-digit'
    });
  };

  const getLevelConfig = (level: string) => {
    switch (level.toUpperCase()) {
      case 'E':
        return {
          bg: 'bg-red-100 border border-red-200',
          text: 'text-red-700',
          dot: 'bg-red-500'
        };
      case 'W':
        return {
          bg: 'bg-amber-100 border border-amber-200',
          text: 'text-amber-700',
          dot: 'bg-amber-500'
        };
      case 'I':
        return {
          bg: 'bg-blue-100 border border-blue-200',
          text: 'text-blue-700',
          dot: 'bg-blue-500'
        };
      case 'D':
        return {
          bg: 'bg-slate-100 border border-slate-200',
          text: 'text-slate-700',
          dot: 'bg-slate-500'
        };
      case 'V':
        return {
          bg: 'bg-slate-100 border border-slate-200',
          text: 'text-slate-600',
          dot: 'bg-slate-400'
        };
      default:
        return {
          bg: 'bg-slate-100 border border-slate-200',
          text: 'text-slate-700',
          dot: 'bg-slate-500'
        };
    }
  };

  const getDeviceColor = (device: string) => {
    // Generate consistent colors based on device name
    const colors = [
      'bg-purple-100 text-purple-800 border border-purple-200',
      'bg-emerald-100 text-emerald-800 border border-emerald-200',
      'bg-cyan-100 text-cyan-800 border border-cyan-200',
      'bg-orange-100 text-orange-800 border border-orange-200',
      'bg-pink-100 text-pink-800 border border-pink-200',
      'bg-indigo-100 text-indigo-800 border border-indigo-200',
    ];

    let hash = 0;
    for (let i = 0; i < device.length; i++) {
      hash = ((hash << 5) - hash + device.charCodeAt(i)) & 0xffffffff;
    }

    return colors[Math.abs(hash) % colors.length];
  };

  if (logs.length === 0) {
    return (
      <div className="flex flex-col items-center justify-center h-full text-slate-500 py-12" style={{ maxHeight }}>
        <div className="p-4 bg-slate-100 rounded-full mb-4">
          <ScrollText className="w-8 h-8" />
        </div>
        <h4 className="font-medium text-slate-900 mb-2">No logs yet</h4>
        <p className="text-sm text-center max-w-sm">
          Logs will appear here in real-time as devices send data
        </p>
      </div>
    );
  }

  return (
    <div
      ref={scrollRef}
      className="bg-slate-900 border border-slate-700 rounded-xl overflow-y-auto font-mono text-sm"
      style={{ maxHeight }}
    >
      <div className="sticky top-0 bg-slate-800 border-b border-slate-700 px-4 py-2 flex items-center space-x-2">
        <Terminal className="w-4 h-4 text-slate-400" />
        <span className="text-slate-300 text-xs font-medium">Live Console</span>
      </div>

      <div className="p-2 space-y-1">
        {logs.map((log, index) => {
          const levelConfig = getLevelConfig(log.level);
          return (
            <div key={index} className="group flex items-start space-x-3 px-3 py-2 hover:bg-slate-800/50 rounded-lg transition-colors">
              <span className="text-slate-500 text-xs whitespace-nowrap font-medium min-w-[4.5rem]">
                {formatTime(log.timestamp)}
              </span>

              <div className="flex items-center space-x-2 min-w-0">
                <span className={`inline-flex items-center px-2 py-0.5 rounded-md text-xs font-medium whitespace-nowrap ${getDeviceColor(log.device)}`}>
                  {log.device}
                </span>

                <div className="flex items-center space-x-1.5">
                  <div className={`w-2 h-2 rounded-full ${levelConfig.dot}`}></div>
                  <span className={`inline-flex items-center px-2 py-0.5 rounded-md text-xs font-bold ${levelConfig.bg} ${levelConfig.text}`}>
                    {log.level}
                  </span>
                </div>

                <span className="text-amber-400 text-xs font-medium whitespace-nowrap">
                  {log.tag}
                </span>
              </div>

              <span className="text-slate-300 text-xs break-all flex-1 leading-relaxed">
                {log.message}
              </span>
            </div>
          );
        })}
      </div>
    </div>
  );
};

export default LogViewer;