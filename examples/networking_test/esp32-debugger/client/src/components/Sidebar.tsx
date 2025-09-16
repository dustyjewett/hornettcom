import { NavLink } from 'react-router-dom';
import { useSocket } from '../contexts/SocketContext';
import { BarChart3, FileText, Activity, Wifi, WifiOff } from 'lucide-react';

const Sidebar = () => {
  const { isConnected, devices } = useSocket();

  const connectedDevices = devices.filter(d => d.status === 'connected').length;

  return (
    <div className="w-64 bg-slate-900 text-white flex flex-col min-h-screen">
      <div className="p-6 border-b border-slate-700">
        <div className="flex items-center space-x-3">
          <div className="p-2 bg-blue-600 rounded-lg">
            <Activity className="w-6 h-6" />
          </div>
          <div>
            <h1 className="text-xl font-bold">ESP32 Debugger</h1>
            <div className="flex items-center mt-2 text-sm">
              {isConnected ? (
                <Wifi className="w-4 h-4 mr-2 text-green-400" />
              ) : (
                <WifiOff className="w-4 h-4 mr-2 text-red-400" />
              )}
              <span className="text-slate-300">
                {isConnected ? `${connectedDevices} devices` : 'Disconnected'}
              </span>
            </div>
          </div>
        </div>
      </div>

      <nav className="flex-1 py-6">
        <div className="space-y-1 px-3">
          <NavLink
            to="/"
            className={({ isActive }) =>
              `flex items-center px-3 py-2.5 rounded-lg text-sm font-medium transition-all duration-200 ${
                isActive
                  ? 'bg-blue-600 text-white shadow-lg'
                  : 'text-slate-300 hover:bg-slate-800 hover:text-white'
              }`
            }
          >
            <BarChart3 className="w-5 h-5 mr-3" />
            Dashboard
          </NavLink>

          <NavLink
            to="/captures"
            className={({ isActive }) =>
              `flex items-center px-3 py-2.5 rounded-lg text-sm font-medium transition-all duration-200 ${
                isActive
                  ? 'bg-blue-600 text-white shadow-lg'
                  : 'text-slate-300 hover:bg-slate-800 hover:text-white'
              }`
            }
          >
            <FileText className="w-5 h-5 mr-3" />
            Captures
          </NavLink>
        </div>
      </nav>

      <div className="p-4 border-t border-slate-700">
        <div className="flex items-center space-x-3 px-3 py-2">
          <div className={`w-2 h-2 rounded-full ${isConnected ? 'bg-green-400' : 'bg-red-400'}`}></div>
          <div className="text-xs text-slate-400">
            Real-time ESP32 monitoring
          </div>
        </div>
      </div>
    </div>
  );
};

export default Sidebar;