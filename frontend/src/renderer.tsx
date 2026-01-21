import React, { useState, createContext, useContext, useCallback } from 'react';
import ReactDOM from 'react-dom/client';
import { HashRouter, Routes, Route, useNavigate, useLocation } from 'react-router-dom';
import { ThemeProvider, createTheme, CssBaseline } from '@mui/material';
import { useHotkeys } from 'react-hotkeys-hook';
import { Dashboard, ModuleDetail, Layout, PlaceholderView, Settings, Analytics, NewNoteDialog, VaultsPage, EventsOverview, TasksOverview } from '@components';

/**
 * Study-Center Renderer Process
 * React application entry point with Material-UI and Routing
 */

// Keyboard shortcuts context
interface ShortcutsContextType {
  openNewNoteDialog: () => void;
  closeNewNoteDialog: () => void;
  isNewNoteDialogOpen: boolean;
}

const ShortcutsContext = createContext<ShortcutsContextType | null>(null);

export const useShortcuts = () => {
  const context = useContext(ShortcutsContext);
  if (!context) {
    throw new Error('useShortcuts must be used within ShortcutsProvider');
  }
  return context;
};

// Material-UI Theme
const theme = createTheme({
  palette: {
    mode: 'light',
    primary: {
      main: '#1976d2',
    },
    secondary: {
      main: '#dc004e',
    },
  },
  typography: {
    fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif',
  },
});

// Global keyboard shortcuts component
const KeyboardShortcuts: React.FC<{
  onNewNote: () => void;
}> = ({ onNewNote }) => {
  const navigate = useNavigate();
  const location = useLocation();

  // Cmd+N: New note
  useHotkeys('meta+n, ctrl+n', (e) => {
    e.preventDefault();
    onNewNote();
  }, { enableOnFormTags: false });

  // Cmd+,: Settings
  useHotkeys('meta+comma, ctrl+comma', (e) => {
    e.preventDefault();
    navigate('/settings');
  }, { enableOnFormTags: false });

  // Cmd+1: Dashboard
  useHotkeys('meta+1, ctrl+1', (e) => {
    e.preventDefault();
    navigate('/');
  }, { enableOnFormTags: false });

  // Cmd+2: Vaults
  useHotkeys('meta+2, ctrl+2', (e) => {
    e.preventDefault();
    navigate('/vaults');
  }, { enableOnFormTags: false });

  // Cmd+3: Statistics
  useHotkeys('meta+3, ctrl+3', (e) => {
    e.preventDefault();
    navigate('/analytics');
  }, { enableOnFormTags: false });

  // Cmd+4: Settings
  useHotkeys('meta+4, ctrl+4', (e) => {
    e.preventDefault();
    navigate('/settings');
  }, { enableOnFormTags: false });

  // Cmd+Backspace: Go back to dashboard
  useHotkeys('meta+backspace, ctrl+backspace', (e) => {
    e.preventDefault();
    if (location.pathname !== '/') {
      navigate('/');
    }
  }, { enableOnFormTags: false });

  return null;
};

// App with shortcuts provider
const AppWithShortcuts: React.FC = () => {
  const [newNoteDialogOpen, setNewNoteDialogOpen] = useState(false);

  const openNewNoteDialog = useCallback(() => {
    setNewNoteDialogOpen(true);
  }, []);

  const closeNewNoteDialog = useCallback(() => {
    setNewNoteDialogOpen(false);
  }, []);

  const shortcutsValue: ShortcutsContextType = {
    openNewNoteDialog,
    closeNewNoteDialog,
    isNewNoteDialogOpen: newNoteDialogOpen
  };

  return (
    <ShortcutsContext.Provider value={shortcutsValue}>
      <KeyboardShortcuts onNewNote={openNewNoteDialog} />
      <Layout>
        <Routes>
          {/* Dashboard - Home */}
          <Route path="/" element={<Dashboard />} />

          {/* Module Detail View (Step 19) */}
          <Route path="/module/:moduleName" element={<ModuleDetail />} />

          {/* Vaults Management */}
          <Route path="/vaults" element={<VaultsPage />} />

          {/* Tasks Overview */}
          <Route path="/tasks" element={<TasksOverview />} />

          {/* Events Overview */}
          <Route path="/events" element={<EventsOverview />} />

          {/* Analytics */}
          <Route path="/analytics" element={<Analytics />} />

          {/* Settings */}
          <Route path="/settings" element={<Settings />} />

          {/* 404 */}
          <Route
            path="*"
            element={
              <PlaceholderView
                title="Seite nicht gefunden"
                description="Die angeforderte Seite existiert nicht"
              />
            }
          />
        </Routes>
      </Layout>

      {/* Global New Note Dialog */}
      <NewNoteDialog
        open={newNoteDialogOpen}
        onClose={closeNewNoteDialog}
      />
    </ShortcutsContext.Provider>
  );
};

const App: React.FC = () => {
  return (
    <ThemeProvider theme={theme}>
      <CssBaseline />
      <HashRouter>
        <AppWithShortcuts />
      </HashRouter>
    </ThemeProvider>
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
