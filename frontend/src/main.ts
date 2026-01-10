import { app, BrowserWindow } from 'electron';
import { spawn, ChildProcess } from 'child_process';
import path from 'path';

/**
 * Study-Center Electron Main Process
 * Handles app lifecycle and backend process management
 */

let mainWindow: BrowserWindow | null = null;
let backendProcess: ChildProcess | null = null;

// Platform detection
const isWindows = process.platform === 'win32';
const isMac = process.platform === 'darwin';
const isDev = !app.isPackaged;

/**
 * Get path to backend binary
 */
function getBackendPath(): string {
  const backendName = isWindows ? 'StudyCenterBackend.exe' : 'StudyCenterBackend';

  if (isDev) {
    // Development mode - backend in build directory
    return path.join(__dirname, '../../backend/build/bin', backendName);
  } else {
    // Production mode - backend bundled with app
    return path.join(process.resourcesPath, 'backend', backendName);
  }
}

/**
 * Start C++ backend process
 */
function startBackend(): void {
  const backendPath = getBackendPath();

  console.log('Starting backend at:', backendPath);

  backendProcess = spawn(backendPath);

  backendProcess.stdout?.on('data', (data) => {
    console.log(`[Backend]: ${data}`);
  });

  backendProcess.stderr?.on('data', (data) => {
    console.error(`[Backend Error]: ${data}`);
  });

  backendProcess.on('close', (code) => {
    console.log(`Backend process exited with code ${code}`);
  });
}

/**
 * Stop backend process
 */
function stopBackend(): void {
  if (backendProcess) {
    console.log('Stopping backend...');
    backendProcess.kill();
    backendProcess = null;
  }
}

/**
 * Create main application window
 */
function createWindow(): void {
  mainWindow = new BrowserWindow({
    width: 1200,
    height: 800,
    minWidth: 800,
    minHeight: 600,
    titleBarStyle: isMac ? 'hiddenInset' : 'default',
    webPreferences: {
      nodeIntegration: true,
      contextIsolation: false,
      devTools: isDev
    }
  });

  // Load the app
  if (isDev) {
    mainWindow.loadFile(path.join(__dirname, 'index.html'));
    mainWindow.webContents.openDevTools();
  } else {
    mainWindow.loadFile(path.join(__dirname, 'index.html'));
  }

  // Handle window close
  mainWindow.on('closed', () => {
    mainWindow = null;
  });
}

/**
 * App Lifecycle Handlers
 */

// App ready - start everything
app.on('ready', () => {
  console.log('Study-Center is starting...');

  // Start backend first
  startBackend();

  // Wait a moment for backend to initialize, then create window
  setTimeout(() => {
    createWindow();
  }, 1000);
});

// All windows closed
app.on('window-all-closed', () => {
  // On macOS, apps typically stay active until Cmd+Q
  if (!isMac) {
    app.quit();
  }
});

// App is activated (macOS)
app.on('activate', () => {
  if (mainWindow === null) {
    createWindow();
  }
});

// App is quitting - cleanup
app.on('quit', () => {
  stopBackend();
});

// Handle uncaught exceptions
process.on('uncaughtException', (error) => {
  console.error('Uncaught Exception:', error);
  stopBackend();
  app.quit();
});
