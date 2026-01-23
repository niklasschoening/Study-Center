import { app, BrowserWindow, Notification, ipcMain, shell } from 'electron';
import { spawn, ChildProcess } from 'child_process';
import path from 'path';
import * as http from 'http';
import * as url from 'url';

/**
 * Study-Center Electron Main Process
 * Handles app lifecycle and backend process management
 */

let mainWindow: BrowserWindow | null = null;
let backendProcess: ChildProcess | null = null;
let notificationCheckInterval: NodeJS.Timeout | null = null;
let notificationsEnabled = true;

// Platform detection
const isWindows = process.platform === 'win32';
const isMac = process.platform === 'darwin';

/**
 * Check if running in development mode
 */
function isDev(): boolean {
  return !app.isPackaged;
}

/**
 * Get path to backend binary
 */
function getBackendPath(): string {
  const backendName = isWindows ? 'StudyCenterBackend.exe' : 'StudyCenterBackend';

  if (isDev()) {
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
 * Notification Service - checks for upcoming deadlines
 */
interface DeadlineItem {
  type: 'task' | 'event';
  title: string;
  category: string;
  dueDate: string;
  sourceFile: string;
}

interface DeadlinesResponse {
  tasks: DeadlineItem[];
  events: DeadlineItem[];
  pendingTaskCount: number;
}

/**
 * Show a native notification
 */
function showNotification(title: string, body: string, onClick?: () => void): void {
  if (!notificationsEnabled || !Notification.isSupported()) {
    return;
  }

  const notification = new Notification({
    title,
    body,
    silent: false
  });

  if (onClick) {
    notification.on('click', onClick);
  }

  notification.show();
}

/**
 * Check for upcoming deadlines and show notifications
 */
async function checkDeadlines(): Promise<void> {
  try {
    const response = await fetch('http://localhost:8765/api/deadlines');
    if (!response.ok) return;

    const data: DeadlinesResponse = await response.json();

    // Update app badge with pending task count
    if (isMac && app.dock) {
      if (data.pendingTaskCount > 0) {
        app.dock.setBadge(String(data.pendingTaskCount));
      } else {
        app.dock.setBadge('');
      }
    }

    // Show notifications for tasks due today
    for (const task of data.tasks) {
      showNotification(
        '📋 Aufgabe fällig',
        `${task.title} (${task.category}) ist heute fällig!`,
        () => {
          // Focus window and navigate to tasks
          if (mainWindow) {
            mainWindow.show();
            mainWindow.focus();
            mainWindow.webContents.send('navigate', '/tasks');
          }
        }
      );
    }

    // Show notifications for events today/tomorrow
    for (const event of data.events) {
      const eventDate = new Date(event.dueDate);
      const today = new Date();
      const isToday = eventDate.toDateString() === today.toDateString();

      showNotification(
        isToday ? '📅 Termin heute' : '📅 Termin morgen',
        `${event.title} (${event.category})`,
        () => {
          if (mainWindow) {
            mainWindow.show();
            mainWindow.focus();
            mainWindow.webContents.send('navigate', '/events');
          }
        }
      );
    }
  } catch (err) {
    // Backend not ready yet, silently ignore
  }
}

/**
 * Start notification checking service
 */
function startNotificationService(): void {
  // Initial check after 5 seconds (give backend time to start)
  setTimeout(() => {
    checkDeadlines();
  }, 5000);

  // Then check every 30 minutes
  notificationCheckInterval = setInterval(() => {
    checkDeadlines();
  }, 30 * 60 * 1000);
}

/**
 * Stop notification service
 */
function stopNotificationService(): void {
  if (notificationCheckInterval) {
    clearInterval(notificationCheckInterval);
    notificationCheckInterval = null;
  }
}

// IPC handlers for notification settings
ipcMain.handle('notifications:setEnabled', (_event, enabled: boolean) => {
  notificationsEnabled = enabled;
  return { success: true };
});

ipcMain.handle('notifications:getEnabled', () => {
  return notificationsEnabled;
});

ipcMain.handle('notifications:checkNow', async () => {
  await checkDeadlines();
  return { success: true };
});

// ====== Google OAuth Flow ======

const GOOGLE_SCOPES = [
  'https://www.googleapis.com/auth/calendar.readonly',
  'https://www.googleapis.com/auth/calendar.events',
  'https://www.googleapis.com/auth/tasks',
  'https://www.googleapis.com/auth/tasks.readonly'
].join(' ');

const REDIRECT_PORT = 8766;
const REDIRECT_URI = `http://localhost:${REDIRECT_PORT}/callback`;

/**
 * Start OAuth flow: open auth window, listen for callback
 */
ipcMain.handle('google:startAuth', async (_event, clientId: string, clientSecret: string) => {
  return new Promise((resolve, reject) => {
    // Build Google OAuth URL
    const authUrl = new URL('https://accounts.google.com/o/oauth2/v2/auth');
    authUrl.searchParams.set('client_id', clientId);
    authUrl.searchParams.set('redirect_uri', REDIRECT_URI);
    authUrl.searchParams.set('response_type', 'code');
    authUrl.searchParams.set('scope', GOOGLE_SCOPES);
    authUrl.searchParams.set('access_type', 'offline');
    authUrl.searchParams.set('prompt', 'consent');

    // Start local HTTP server to catch the callback
    const server = http.createServer(async (req, res) => {
      const parsedUrl = url.parse(req.url || '', true);

      if (parsedUrl.pathname === '/callback') {
        const code = parsedUrl.query.code as string;
        const error = parsedUrl.query.error as string;

        if (error) {
          res.writeHead(200, { 'Content-Type': 'text/html' });
          res.end('<html><body><h2>Authentifizierung fehlgeschlagen</h2><p>Du kannst dieses Fenster schließen.</p></body></html>');
          server.close();
          reject(new Error(error));
          return;
        }

        if (code) {
          // Exchange code for tokens
          try {
            const tokenResponse = await exchangeCodeForTokens(code, clientId, clientSecret);
            res.writeHead(200, { 'Content-Type': 'text/html' });
            res.end('<html><body><h2>Erfolgreich verbunden!</h2><p>Du kannst dieses Fenster schließen.</p></body></html>');
            server.close();

            // Save tokens to backend
            await fetch('http://localhost:8765/api/auth/google/save-tokens', {
              method: 'POST',
              headers: { 'Content-Type': 'application/json' },
              body: JSON.stringify(tokenResponse)
            });

            resolve({ success: true });
          } catch (err: any) {
            res.writeHead(200, { 'Content-Type': 'text/html' });
            res.end('<html><body><h2>Token-Austausch fehlgeschlagen</h2><p>' + err.message + '</p></body></html>');
            server.close();
            reject(err);
          }
        }
      }
    });

    server.listen(REDIRECT_PORT, () => {
      // Open auth URL in default browser
      shell.openExternal(authUrl.toString());
    });

    // Timeout after 2 minutes
    setTimeout(() => {
      server.close();
      reject(new Error('OAuth timeout'));
    }, 120000);
  });
});

/**
 * Exchange authorization code for access/refresh tokens
 */
async function exchangeCodeForTokens(code: string, clientId: string, clientSecret: string): Promise<any> {
  const params = new URLSearchParams();
  params.set('code', code);
  params.set('client_id', clientId);
  params.set('client_secret', clientSecret);
  params.set('redirect_uri', REDIRECT_URI);
  params.set('grant_type', 'authorization_code');

  const response = await fetch('https://oauth2.googleapis.com/token', {
    method: 'POST',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
    body: params.toString()
  });

  if (!response.ok) {
    const error = await response.text();
    throw new Error(`Token exchange failed: ${error}`);
  }

  return response.json();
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
      devTools: isDev()
    }
  });

  // Load the app
  if (isDev()) {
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
    startNotificationService();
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
  stopNotificationService();
  stopBackend();
});

// Handle uncaught exceptions
process.on('uncaughtException', (error) => {
  console.error('Uncaught Exception:', error);
  stopBackend();
  app.quit();
});
