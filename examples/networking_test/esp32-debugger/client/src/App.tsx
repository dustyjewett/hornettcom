import { BrowserRouter as Router, Routes, Route } from 'react-router-dom';
import { SocketProvider } from './contexts/SocketContext';
import Sidebar from './components/Sidebar';
import Dashboard from './pages/Dashboard';
import CapturesPage from './pages/CapturesPage';
import CaptureDetailPage from './pages/CaptureDetailPage';
import CaptureAnalysisPage from './pages/CaptureAnalysisPage';

function App() {
  return (
    <SocketProvider>
      <Router>
        <div className="flex h-screen bg-gray-50">
          <Sidebar />
          <main className="flex-1 overflow-hidden">
            <Routes>
              <Route path="/" element={<Dashboard />} />
              <Route path="/captures" element={<CapturesPage />} />
              <Route path="/captures/:id" element={<CaptureDetailPage />} />
              <Route path="/captures/:id/analysis" element={<CaptureAnalysisPage />} />
            </Routes>
          </main>
        </div>
      </Router>
    </SocketProvider>
  );
}

export default App;
