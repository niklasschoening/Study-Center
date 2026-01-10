import React from 'react';
import ReactDOM from 'react-dom/client';

/**
 * Study-Center Renderer Process
 * React application entry point
 */

const App: React.FC = () => {
  return (
    <div style={{
      padding: '2rem',
      fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif'
    }}>
      <h1>Study-Center v1.0.0</h1>
      <p>Welcome to Study-Center! 🎓</p>

      <div style={{ marginTop: '2rem' }}>
        <h2>Setup Complete ✓</h2>
        <ul>
          <li>✅ Project Structure</li>
          <li>✅ Backend (C++)</li>
          <li>✅ Frontend (Electron + React)</li>
          <li>⏳ HTTP Server (Coming in Step 2)</li>
          <li>⏳ Vault Management (Coming in Step 4)</li>
        </ul>
      </div>

      <div style={{
        marginTop: '2rem',
        padding: '1rem',
        backgroundColor: '#f0f0f0',
        borderRadius: '8px'
      }}>
        <h3>Next Steps:</h3>
        <p>Step 2: Implement C++ HTTP Server with cpp-httplib</p>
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
