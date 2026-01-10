import React, { useEffect, useState } from 'react';
import ReactDOM from 'react-dom/client';
import { BackendService } from './services/BackendService';

/**
 * Study-Center Renderer Process
 * React application entry point
 */

const App: React.FC = () => {
  const [backendStatus, setBackendStatus] = useState<'checking' | 'connected' | 'error'>('checking');
  const [pingMessage, setPingMessage] = useState<string>('');
  const [error, setError] = useState<string>('');

  useEffect(() => {
    checkBackend();
  }, []);

  const checkBackend = async () => {
    try {
      setBackendStatus('checking');
      setError('');

      // Test health endpoint
      const health = await BackendService.health();
      console.log('Health check:', health);

      // Test ping endpoint
      const ping = await BackendService.ping();
      console.log('Ping response:', ping);

      setPingMessage(ping.message);
      setBackendStatus('connected');
    } catch (err) {
      console.error('Backend connection failed:', err);
      setError(err instanceof Error ? err.message : 'Unknown error');
      setBackendStatus('error');
    }
  };

  return (
    <div style={{
      padding: '2rem',
      fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif',
      maxWidth: '800px',
      margin: '0 auto'
    }}>
      <h1>Study-Center v1.0.0</h1>
      <p>Willkommen bei Study-Center! 🎓</p>

      {/* Backend Status */}
      <div style={{
        marginTop: '2rem',
        padding: '1rem',
        backgroundColor: backendStatus === 'connected' ? '#d4edda' : backendStatus === 'error' ? '#f8d7da' : '#fff3cd',
        borderRadius: '8px',
        border: `1px solid ${backendStatus === 'connected' ? '#c3e6cb' : backendStatus === 'error' ? '#f5c6cb' : '#ffeeba'}`
      }}>
        <h3 style={{ marginTop: 0 }}>Backend Status:</h3>
        {backendStatus === 'checking' && <p>Verbindung wird geprüft...</p>}
        {backendStatus === 'connected' && (
          <>
            <p style={{ color: '#155724' }}>✅ Verbunden mit C++ Backend</p>
            <p style={{ fontSize: '0.9rem', color: '#155724' }}>
              Ping Response: "{pingMessage}"
            </p>
          </>
        )}
        {backendStatus === 'error' && (
          <>
            <p style={{ color: '#721c24' }}>❌ Backend nicht erreichbar</p>
            <p style={{ fontSize: '0.9rem', color: '#721c24' }}>
              Fehler: {error}
            </p>
            <button
              onClick={checkBackend}
              style={{
                marginTop: '0.5rem',
                padding: '0.5rem 1rem',
                backgroundColor: '#007bff',
                color: 'white',
                border: 'none',
                borderRadius: '4px',
                cursor: 'pointer'
              }}
            >
              Erneut versuchen
            </button>
          </>
        )}
      </div>

      {/* Progress */}
      <div style={{ marginTop: '2rem' }}>
        <h2>Setup Progress ✓</h2>
        <ul>
          <li>✅ Step 1: Project Structure</li>
          <li>✅ Step 2: C++ HTTP Server</li>
          <li>✅ Step 3: Electron Frontend Integration</li>
          <li>⏳ Step 4: File Scanner</li>
          <li>⏳ Step 5: Vault Management</li>
        </ul>
      </div>

      {/* Next Steps */}
      <div style={{
        marginTop: '2rem',
        padding: '1rem',
        backgroundColor: '#e7f3ff',
        borderRadius: '8px',
        border: '1px solid #b8daff'
      }}>
        <h3 style={{ marginTop: 0 }}>Nächste Schritte:</h3>
        <p>Step 4: File Scanner - Vault-Verzeichnis scannen und .md Files finden</p>
      </div>
    </div>
  );
};

// Mount the app
const root = ReactDOM.createRoot(
  document.getElementById('root') as HTMLElement
);

root.render(
  <React.StrictMode>
    <App />
  </React.StrictMode>
);
