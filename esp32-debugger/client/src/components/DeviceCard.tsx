import { CheckCircle, XCircle, AlertCircle, Clock, ArrowUpRight, ArrowDownRight, AlertTriangle } from 'lucide-react';

interface Device {
  path: string;
  name: string;
  status: 'connected' | 'disconnected' | 'error';
  lastSeen: Date;
  messagesReceived: number;
  messagesSent: number;
  errors: number;
}

interface DeviceCardProps {
  device: Device;
}

const DeviceCard: React.FC<DeviceCardProps> = ({ device }) => {
  const getStatusConfig = (status: string) => {
    switch (status) {
      case 'connected':
        return {
          bg: 'bg-green-50 border-green-200',
          text: 'text-green-800',
          icon: CheckCircle,
          badge: 'bg-green-100 text-green-700'
        };
      case 'disconnected':
        return {
          bg: 'bg-slate-50 border-slate-200',
          text: 'text-slate-800',
          icon: XCircle,
          badge: 'bg-slate-100 text-slate-700'
        };
      case 'error':
        return {
          bg: 'bg-red-50 border-red-200',
          text: 'text-red-800',
          icon: AlertCircle,
          badge: 'bg-red-100 text-red-700'
        };
      default:
        return {
          bg: 'bg-slate-50 border-slate-200',
          text: 'text-slate-800',
          icon: XCircle,
          badge: 'bg-slate-100 text-slate-700'
        };
    }
  };

  const formatLastSeen = (lastSeen: Date) => {
    const now = new Date();
    const diff = now.getTime() - new Date(lastSeen).getTime();
    const seconds = Math.floor(diff / 1000);

    if (seconds < 60) return `${seconds}s ago`;
    const minutes = Math.floor(seconds / 60);
    if (minutes < 60) return `${minutes}m ago`;
    const hours = Math.floor(minutes / 60);
    return `${hours}h ago`;
  };

  const statusConfig = getStatusConfig(device.status);
  const StatusIcon = statusConfig.icon;

  return (
    <div className={`border rounded-xl p-5 transition-all duration-200 hover:shadow-md ${statusConfig.bg}`}>
      <div className="flex items-start justify-between mb-4">
        <div className="flex items-center space-x-3">
          <div className={`p-1.5 rounded-lg ${statusConfig.badge}`}>
            <StatusIcon className="w-4 h-4" />
          </div>
          <div>
            <h4 className={`font-semibold text-lg ${statusConfig.text}`}>{device.name}</h4>
            <span className={`inline-flex items-center px-2 py-1 text-xs font-medium rounded-full ${statusConfig.badge} mt-1`}>
              {device.status}
            </span>
          </div>
        </div>
      </div>

      <div className="grid grid-cols-2 gap-4 mb-4">
        <div className="space-y-3">
          <div className="flex items-center justify-between">
            <div className="flex items-center text-sm text-slate-600">
              <Clock className="w-4 h-4 mr-1.5" />
              <span>Last seen</span>
            </div>
            <span className="text-sm font-medium text-slate-900">
              {formatLastSeen(device.lastSeen)}
            </span>
          </div>

          <div className="flex items-center justify-between">
            <div className="flex items-center text-sm text-slate-600">
              <ArrowUpRight className="w-4 h-4 mr-1.5" />
              <span>Sent</span>
            </div>
            <span className="text-sm font-medium text-slate-900">
              {device.messagesSent}
            </span>
          </div>
        </div>

        <div className="space-y-3">
          <div className="flex items-center justify-between">
            <div className="flex items-center text-sm text-slate-600">
              <ArrowDownRight className="w-4 h-4 mr-1.5" />
              <span>Received</span>
            </div>
            <span className="text-sm font-medium text-slate-900">
              {device.messagesReceived}
            </span>
          </div>

          {device.errors > 0 && (
            <div className="flex items-center justify-between">
              <div className="flex items-center text-sm text-red-600">
                <AlertTriangle className="w-4 h-4 mr-1.5" />
                <span>Errors</span>
              </div>
              <span className="text-sm font-medium text-red-700">
                {device.errors}
              </span>
            </div>
          )}
        </div>
      </div>

      <div className="pt-3 border-t border-slate-200">
        <div className="text-xs text-slate-500 font-mono truncate" title={device.path}>
          {device.path}
        </div>
      </div>
    </div>
  );
};

export default DeviceCard;