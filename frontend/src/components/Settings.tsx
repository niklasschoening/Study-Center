import React, { useState, useEffect } from 'react';
import {
  Container,
  Typography,
  Box,
  Paper,
  List,
  ListItem,
  ListItemText,
  ListItemSecondaryAction,
  ListItemButton,
  ListItemIcon,
  IconButton,
  Button,
  TextField,
  Dialog,
  DialogTitle,
  DialogContent,
  DialogActions,
  Alert,
  CircularProgress,
  Divider,
  Stack,
  Switch,
  FormControlLabel,
  Chip,
  Grid
} from '@mui/material';
import {
  Add as AddIcon,
  Delete as DeleteIcon,
  Folder as FolderIcon,
  Refresh as RefreshIcon,
  Google as GoogleIcon,
  Palette as PaletteIcon,
  Info as InfoIcon,
  Description as TemplateIcon,
  Check as CheckIcon,
  Close as CloseIcon,
  Backup as BackupIcon,
  Notifications as NotificationsIcon
} from '@mui/icons-material';
import { BackendService } from '@services/BackendService';
import { Vault } from '@models';
import { colors } from '../theme';
import { useThemeMode } from '../renderer';

type SettingsTab = 'vaults' | 'google' | 'notifications' | 'templates' | 'appearance' | 'about';

// Electron IPC interface for notifications
declare global {
  interface Window {
    require: (module: string) => {
      ipcRenderer: {
        invoke: (channel: string, ...args: unknown[]) => Promise<unknown>;
      };
    };
  }
}

export const Settings: React.FC = () => {
  const [activeTab, setActiveTab] = useState<SettingsTab>('vaults');
  const [vaults, setVaults] = useState<Vault[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);
  const [success, setSuccess] = useState<string | null>(null);

  // Add vault dialog
  const [addDialogOpen, setAddDialogOpen] = useState(false);
  const [newVaultName, setNewVaultName] = useState('');
  const [newVaultPath, setNewVaultPath] = useState('');
  const [adding, setAdding] = useState(false);

  // Google Auth state
  const [googleAuth, setGoogleAuth] = useState<{ authenticated: boolean; hasToken: boolean } | null>(null);
  const [syncStatus, setSyncStatus] = useState<{ tasks: number; events: number } | null>(null);
  const [googleClientId, setGoogleClientId] = useState(() => localStorage.getItem('googleClientId') || '');
  const [googleClientSecret, setGoogleClientSecret] = useState(() => localStorage.getItem('googleClientSecret') || '');
  const [authLoading, setAuthLoading] = useState(false);

  // Theme mode
  const { mode, toggleMode } = useThemeMode();

  // Backup state
  const [backupInProgress, setBackupInProgress] = useState(false);

  // Notifications state
  const [notificationsEnabled, setNotificationsEnabled] = useState(true);
  const [checkingNow, setCheckingNow] = useState(false);

  const loadVaults = async () => {
    setLoading(true);
    setError(null);
    try {
      const data = await BackendService.listVaults();
      setVaults(data);
    } catch (err) {
      console.error('Failed to load vaults:', err);
      setError('Fehler beim Laden der Vaults');
    } finally {
      setLoading(false);
    }
  };

  const loadGoogleStatus = async () => {
    try {
      const status = await BackendService.getGoogleAuthStatus();
      setGoogleAuth(status);
      if (status.authenticated) {
        const sync = await BackendService.getSyncStatus();
        setSyncStatus({ tasks: sync.tasks, events: sync.events });
      }
    } catch (err) {
      console.error('Failed to load Google status:', err);
      setGoogleAuth({ authenticated: false, hasToken: false });
    }
  };

  const loadNotificationSettings = async () => {
    try {
      const { ipcRenderer } = window.require('electron');
      const enabled = await ipcRenderer.invoke('notifications:getEnabled');
      setNotificationsEnabled(enabled as boolean);
    } catch (err) {
      console.error('Failed to load notification settings:', err);
    }
  };

  useEffect(() => {
    loadVaults();
    loadGoogleStatus();
    loadNotificationSettings();
  }, []);

  const handleAddVault = async () => {
    if (!newVaultName.trim() || !newVaultPath.trim()) {
      setError('Bitte Name und Pfad angeben');
      return;
    }

    setAdding(true);
    setError(null);

    try {
      await BackendService.addVault(newVaultName, newVaultPath);
      setSuccess(`Vault "${newVaultName}" erfolgreich hinzugefügt`);
      setAddDialogOpen(false);
      setNewVaultName('');
      setNewVaultPath('');
      loadVaults();
    } catch (err: unknown) {
      console.error('Failed to add vault:', err);
      const message = err instanceof Error ? err.message : 'Unbekannter Fehler';
      setError(`Fehler beim Hinzufügen: ${message}`);
    } finally {
      setAdding(false);
    }
  };

  const handleRemoveVault = async (vault: Vault) => {
    if (!confirm(`Vault "${vault.name}" wirklich entfernen?`)) {
      return;
    }

    try {
      await BackendService.removeVault(vault.id);
      setSuccess(`Vault "${vault.name}" entfernt`);
      loadVaults();
    } catch (err) {
      console.error('Failed to remove vault:', err);
      setError('Fehler beim Entfernen des Vaults');
    }
  };

  const handleGoogleConnect = async () => {
    if (!googleClientId || !googleClientSecret) {
      setError('Bitte Client ID und Client Secret eingeben');
      return;
    }

    // Save credentials to localStorage
    localStorage.setItem('googleClientId', googleClientId);
    localStorage.setItem('googleClientSecret', googleClientSecret);

    setAuthLoading(true);
    setError(null);
    try {
      await BackendService.startGoogleAuth(googleClientId, googleClientSecret);
      // Refresh auth status
      const status = await BackendService.getGoogleAuthStatus();
      setGoogleAuth(status);
      setSuccess('Erfolgreich mit Google verbunden!');
    } catch (err: any) {
      console.error('Google auth failed:', err);
      setError('Google-Authentifizierung fehlgeschlagen: ' + (err.message || 'Unbekannter Fehler'));
    } finally {
      setAuthLoading(false);
    }
  };

  const handleGoogleLogout = async () => {
    try {
      await BackendService.googleLogout();
      setGoogleAuth({ authenticated: false, hasToken: false });
      setSyncStatus(null);
      setSuccess('Erfolgreich von Google abgemeldet');
    } catch (err) {
      console.error('Failed to logout:', err);
      setError('Fehler beim Abmelden');
    }
  };

  const handleCreateBackup = async () => {
    setBackupInProgress(true);
    setError(null);
    try {
      const result = await BackendService.createBackup();
      setSuccess(`Backup erstellt: ${result.path}`);
    } catch (err) {
      console.error('Failed to create backup:', err);
      setError('Fehler beim Erstellen des Backups');
    } finally {
      setBackupInProgress(false);
    }
  };

  const handleToggleNotifications = async (enabled: boolean) => {
    try {
      const { ipcRenderer } = window.require('electron');
      await ipcRenderer.invoke('notifications:setEnabled', enabled);
      setNotificationsEnabled(enabled);
      setSuccess(enabled ? 'Benachrichtigungen aktiviert' : 'Benachrichtigungen deaktiviert');
    } catch (err) {
      console.error('Failed to toggle notifications:', err);
      setError('Fehler beim Ändern der Benachrichtigungseinstellung');
    }
  };

  const handleCheckDeadlinesNow = async () => {
    setCheckingNow(true);
    try {
      const { ipcRenderer } = window.require('electron');
      await ipcRenderer.invoke('notifications:checkNow');
      setSuccess('Deadlines wurden überprüft');
    } catch (err) {
      console.error('Failed to check deadlines:', err);
      setError('Fehler beim Überprüfen der Deadlines');
    } finally {
      setCheckingNow(false);
    }
  };

  const formatDate = (dateStr: string): string => {
    return new Date(dateStr).toLocaleDateString('de-DE', {
      day: '2-digit',
      month: '2-digit',
      year: 'numeric',
      hour: '2-digit',
      minute: '2-digit'
    });
  };

  const menuItems: { id: SettingsTab; label: string; icon: React.ReactNode }[] = [
    { id: 'vaults', label: 'Vaults', icon: <FolderIcon /> },
    { id: 'google', label: 'Google Integration', icon: <GoogleIcon /> },
    { id: 'notifications', label: 'Benachrichtigungen', icon: <NotificationsIcon /> },
    { id: 'templates', label: 'Templates', icon: <TemplateIcon /> },
    { id: 'appearance', label: 'Darstellung', icon: <PaletteIcon /> },
    { id: 'about', label: 'Über', icon: <InfoIcon /> }
  ];

  const renderVaultsTab = () => (
    <Paper sx={{ mb: 3 }}>
      <Box sx={{ p: 2, bgcolor: 'primary.main', color: 'white' }}>
        <Stack direction="row" justifyContent="space-between" alignItems="center">
          <Typography variant="h6">
            <FolderIcon sx={{ mr: 1, verticalAlign: 'middle' }} />
            Obsidian Vaults
          </Typography>
          <Stack direction="row" spacing={1}>
            <IconButton color="inherit" onClick={loadVaults} size="small">
              <RefreshIcon />
            </IconButton>
            <Button
              variant="contained"
              color="secondary"
              startIcon={<AddIcon />}
              onClick={() => setAddDialogOpen(true)}
              size="small"
            >
              Vault hinzufügen
            </Button>
          </Stack>
        </Stack>
      </Box>

      {loading ? (
        <Box sx={{ p: 4, textAlign: 'center' }}>
          <CircularProgress />
        </Box>
      ) : vaults.length === 0 ? (
        <Box sx={{ p: 4, textAlign: 'center' }}>
          <Typography color="text.secondary" gutterBottom>
            Noch keine Vaults konfiguriert
          </Typography>
          <Typography variant="body2" color="text.secondary" paragraph>
            Füge deinen Obsidian Vault hinzu, um loszulegen.
          </Typography>
          <Button
            variant="outlined"
            startIcon={<AddIcon />}
            onClick={() => setAddDialogOpen(true)}
          >
            Ersten Vault hinzufügen
          </Button>
        </Box>
      ) : (
        <List>
          {vaults.map((vault, index) => (
            <React.Fragment key={vault.id}>
              <ListItem>
                <ListItemText
                  primary={vault.name}
                  secondary={
                    <>
                      <Typography component="span" variant="body2" color="text.secondary">
                        {vault.path}
                      </Typography>
                      <br />
                      <Typography component="span" variant="caption" color="text.secondary">
                        Hinzugefügt: {formatDate(vault.created)}
                      </Typography>
                    </>
                  }
                />
                <ListItemSecondaryAction>
                  <IconButton
                    edge="end"
                    color="error"
                    onClick={() => handleRemoveVault(vault)}
                  >
                    <DeleteIcon />
                  </IconButton>
                </ListItemSecondaryAction>
              </ListItem>
              {index < vaults.length - 1 && <Divider />}
            </React.Fragment>
          ))}
        </List>
      )}

      {/* Backup Section */}
      {vaults.length > 0 && (
        <Box sx={{ p: 2, bgcolor: 'background.default', borderTop: 1, borderColor: 'divider' }}>
          <Stack direction="row" justifyContent="space-between" alignItems="center">
            <Box>
              <Typography variant="subtitle2">Backup erstellen</Typography>
              <Typography variant="body2" color="text.secondary">
                Erstellt ein Archiv deines Vaults im Downloads-Ordner
              </Typography>
            </Box>
            <Button
              variant="outlined"
              startIcon={backupInProgress ? <CircularProgress size={20} /> : <BackupIcon />}
              onClick={handleCreateBackup}
              disabled={backupInProgress}
            >
              {backupInProgress ? 'Erstelle...' : 'Backup'}
            </Button>
          </Stack>
        </Box>
      )}
    </Paper>
  );

  const renderGoogleTab = () => (
    <Paper sx={{ p: 3 }}>
      <Typography variant="h6" gutterBottom>
        <GoogleIcon sx={{ mr: 1, verticalAlign: 'middle' }} />
        Google Integration
      </Typography>

      <Box sx={{ mt: 3 }}>
        <Stack direction="row" alignItems="center" spacing={2} sx={{ mb: 3 }}>
          <Typography variant="body1">Status:</Typography>
          {googleAuth?.authenticated ? (
            <Chip
              icon={<CheckIcon />}
              label="Verbunden"
              color="success"
              variant="outlined"
            />
          ) : (
            <Chip
              icon={<CloseIcon />}
              label="Nicht verbunden"
              color="default"
              variant="outlined"
            />
          )}
        </Stack>

        {googleAuth?.authenticated ? (
          <>
            <Box sx={{ mb: 3, p: 2, bgcolor: 'background.default', borderRadius: 1 }}>
              <Typography variant="subtitle2" gutterBottom>
                Synchronisierte Elemente:
              </Typography>
              <Stack direction="row" spacing={3}>
                <Box>
                  <Typography variant="h5" color="primary">
                    {syncStatus?.tasks ?? 0}
                  </Typography>
                  <Typography variant="caption">Aufgaben</Typography>
                </Box>
                <Box>
                  <Typography variant="h5" color="primary">
                    {syncStatus?.events ?? 0}
                  </Typography>
                  <Typography variant="caption">Termine</Typography>
                </Box>
              </Stack>
            </Box>

            <Button
              variant="outlined"
              color="error"
              onClick={handleGoogleLogout}
              startIcon={<CloseIcon />}
            >
              Verbindung trennen
            </Button>
          </>
        ) : (
          <Box>
            <Typography variant="body2" color="text.secondary" paragraph>
              Verbinde dein Google-Konto, um Aufgaben mit Google Tasks und Termine
              mit Google Calendar zu synchronisieren.
            </Typography>

            <Box sx={{ mb: 3 }}>
              <TextField
                label="Google Client ID"
                value={googleClientId}
                onChange={(e) => setGoogleClientId(e.target.value)}
                fullWidth
                size="small"
                sx={{ mb: 2 }}
                placeholder="xxxx.apps.googleusercontent.com"
              />
              <TextField
                label="Google Client Secret"
                value={googleClientSecret}
                onChange={(e) => setGoogleClientSecret(e.target.value)}
                fullWidth
                size="small"
                type="password"
                placeholder="GOCSPX-..."
              />
              <Typography variant="caption" color="text.secondary" sx={{ display: 'block', mt: 1 }}>
                Erstelle OAuth-Credentials in der Google Cloud Console unter APIs &amp; Services → Credentials.
                Redirect URI: http://localhost:8766/callback
              </Typography>
            </Box>

            <Button
              variant="contained"
              startIcon={<GoogleIcon />}
              onClick={handleGoogleConnect}
              disabled={!googleClientId || !googleClientSecret || authLoading}
            >
              {authLoading ? 'Verbinde...' : 'Mit Google verbinden'}
            </Button>
          </Box>
        )}
      </Box>
    </Paper>
  );

  const renderTemplatesTab = () => (
    <Paper sx={{ p: 3 }}>
      <Typography variant="h6" gutterBottom>
        <TemplateIcon sx={{ mr: 1, verticalAlign: 'middle' }} />
        Notiz-Templates
      </Typography>

      <Typography variant="body2" color="text.secondary" paragraph>
        Templates werden beim Erstellen neuer Notizen verwendet.
      </Typography>

      <Grid container spacing={2}>
        {[
          { name: 'Standard', description: 'Einfache Notiz mit Inhalt-Sektion' },
          { name: 'Vorlesung', description: 'Themen, Notizen und Fragen' },
          { name: 'Übung', description: 'Aufgaben und Lösungen' },
          { name: 'Zusammenfassung', description: 'Kernkonzepte und Formeln' }
        ].map((template) => (
          <Grid size={{ xs: 12, sm: 6 }} key={template.name}>
            <Paper variant="outlined" sx={{ p: 2 }}>
              <Typography variant="subtitle1" fontWeight="medium">
                {template.name}
              </Typography>
              <Typography variant="body2" color="text.secondary">
                {template.description}
              </Typography>
            </Paper>
          </Grid>
        ))}
      </Grid>

      <Box sx={{ mt: 3 }}>
        <Typography variant="body2" color="text.secondary">
          Benutzerdefinierte Templates werden in einer zukünftigen Version unterstützt.
        </Typography>
      </Box>
    </Paper>
  );

  const renderNotificationsTab = () => (
    <Paper sx={{ p: 3 }}>
      <Typography variant="h6" gutterBottom>
        <NotificationsIcon sx={{ mr: 1, verticalAlign: 'middle' }} />
        Benachrichtigungen
      </Typography>

      <Typography variant="body2" color="text.secondary" paragraph>
        Erhalte Erinnerungen für fällige Aufgaben und bevorstehende Termine.
      </Typography>

      <Box sx={{ mt: 3 }}>
        <FormControlLabel
          control={
            <Switch
              checked={notificationsEnabled}
              onChange={(e) => handleToggleNotifications(e.target.checked)}
            />
          }
          label="Desktop-Benachrichtigungen aktivieren"
        />
        <Typography variant="body2" color="text.secondary" sx={{ ml: 4, mb: 3 }}>
          Zeigt Benachrichtigungen für Aufgaben, die heute fällig sind, und Termine
          in den nächsten 24 Stunden.
        </Typography>

        <Divider sx={{ my: 2 }} />

        <Typography variant="subtitle2" gutterBottom>
          Benachrichtigungsintervall
        </Typography>
        <Typography variant="body2" color="text.secondary" paragraph>
          Deadlines werden alle 30 Minuten überprüft.
        </Typography>

        <Divider sx={{ my: 2 }} />

        <Typography variant="subtitle2" gutterBottom>
          App-Badge
        </Typography>
        <Typography variant="body2" color="text.secondary" paragraph>
          Das App-Symbol im Dock zeigt die Anzahl der offenen Aufgaben an (nur macOS).
        </Typography>

        <Divider sx={{ my: 2 }} />

        <Box sx={{ mt: 3 }}>
          <Button
            variant="outlined"
            startIcon={checkingNow ? <CircularProgress size={20} /> : <RefreshIcon />}
            onClick={handleCheckDeadlinesNow}
            disabled={checkingNow || !notificationsEnabled}
          >
            {checkingNow ? 'Prüfe...' : 'Deadlines jetzt prüfen'}
          </Button>
        </Box>
      </Box>
    </Paper>
  );

  const renderAppearanceTab = () => (
    <Paper sx={{ p: 3 }}>
      <Typography variant="h6" gutterBottom>
        <PaletteIcon sx={{ mr: 1, verticalAlign: 'middle' }} />
        Darstellung
      </Typography>

      <Box sx={{ mt: 2 }}>
        <FormControlLabel
          control={
            <Switch
              checked={mode === 'dark'}
              onChange={toggleMode}
            />
          }
          label="Dark Mode"
        />
        <Typography variant="body2" color="text.secondary" sx={{ ml: 4 }}>
          {mode === 'dark' ? 'Dunkles Farbschema aktiv' : 'Helles Farbschema aktiv'}
        </Typography>
      </Box>

      <Divider sx={{ my: 3 }} />

      <Typography variant="subtitle2" gutterBottom>
        Farbschema
      </Typography>
      <Stack direction="row" spacing={1} sx={{ mt: 1 }}>
        {[colors.primary.main, colors.secondary.main, colors.primary.light, colors.secondary.light, colors.secondary.dark].map((color) => (
          <Box
            key={color}
            sx={{
              width: 40,
              height: 40,
              bgcolor: color,
              borderRadius: 1,
              cursor: 'pointer',
              border: color === colors.primary.main ? '3px solid white' : 'none'
            }}
          />
        ))}
      </Stack>
      <Typography variant="body2" color="text.secondary" sx={{ mt: 1 }}>
        Benutzerdefinierte Farben werden in einer zukünftigen Version unterstützt.
      </Typography>
    </Paper>
  );

  const renderAboutTab = () => (
    <Paper sx={{ p: 3 }}>
      <Typography variant="h6" gutterBottom>
        <InfoIcon sx={{ mr: 1, verticalAlign: 'middle' }} />
        Über Study-Center
      </Typography>

      <Box sx={{ mt: 2 }}>
        <Typography variant="h4" fontWeight="bold" color="primary" gutterBottom>
          Study-Center
        </Typography>
        <Typography variant="body1" gutterBottom>
          Version 1.0.0
        </Typography>

        <Divider sx={{ my: 2 }} />

        <Typography variant="body2" color="text.secondary" paragraph>
          Study-Center ist eine Desktop-App zur Verwaltung deiner Obsidian-Notizen
          für das Studium. Es extrahiert automatisch Aufgaben, Termine und Formeln
          aus deinen Markdown-Dateien.
        </Typography>

        <Typography variant="subtitle2" gutterBottom sx={{ mt: 2 }}>
          Features:
        </Typography>
        <List dense>
          {[
            'Obsidian Vault Integration',
            'Automatische Aufgaben-Extraktion',
            'Termin-Erkennung & Google Calendar Sync',
            'Formelsammlungen generieren',
            'Google Tasks Integration',
            'Volltextsuche'
          ].map((feature) => (
            <ListItem key={feature} sx={{ py: 0 }}>
              <ListItemIcon sx={{ minWidth: 30 }}>
                <CheckIcon color="success" fontSize="small" />
              </ListItemIcon>
              <ListItemText primary={feature} />
            </ListItem>
          ))}
        </List>

        <Divider sx={{ my: 2 }} />

        <Typography variant="body2" color="text.secondary">
          Entwickelt mit Electron, React, Material-UI und C++
        </Typography>
      </Box>
    </Paper>
  );

  return (
    <Container maxWidth="lg" sx={{ py: 4 }}>
      <Typography variant="h4" component="h1" fontWeight="bold" gutterBottom>
        Einstellungen
      </Typography>

      {/* Alerts */}
      {error && (
        <Alert severity="error" sx={{ mb: 2 }} onClose={() => setError(null)}>
          {error}
        </Alert>
      )}
      {success && (
        <Alert severity="success" sx={{ mb: 2 }} onClose={() => setSuccess(null)}>
          {success}
        </Alert>
      )}

      <Grid container spacing={3}>
        {/* Sidebar */}
        <Grid size={{ xs: 12, md: 3 }}>
          <Paper>
            <List>
              {menuItems.map((item) => (
                <ListItemButton
                  key={item.id}
                  selected={activeTab === item.id}
                  onClick={() => setActiveTab(item.id)}
                >
                  <ListItemIcon>{item.icon}</ListItemIcon>
                  <ListItemText primary={item.label} />
                </ListItemButton>
              ))}
            </List>
          </Paper>
        </Grid>

        {/* Content */}
        <Grid size={{ xs: 12, md: 9 }}>
          {activeTab === 'vaults' && renderVaultsTab()}
          {activeTab === 'google' && renderGoogleTab()}
          {activeTab === 'notifications' && renderNotificationsTab()}
          {activeTab === 'templates' && renderTemplatesTab()}
          {activeTab === 'appearance' && renderAppearanceTab()}
          {activeTab === 'about' && renderAboutTab()}
        </Grid>
      </Grid>

      {/* Add Vault Dialog */}
      <Dialog open={addDialogOpen} onClose={() => setAddDialogOpen(false)} maxWidth="sm" fullWidth>
        <DialogTitle>Vault hinzufügen</DialogTitle>
        <DialogContent>
          <Box sx={{ pt: 1, display: 'flex', flexDirection: 'column', gap: 2 }}>
            <TextField
              label="Name"
              value={newVaultName}
              onChange={(e) => setNewVaultName(e.target.value)}
              fullWidth
              autoFocus
              placeholder="z.B. Studium"
              disabled={adding}
            />
            <TextField
              label="Pfad zum Vault"
              value={newVaultPath}
              onChange={(e) => setNewVaultPath(e.target.value)}
              fullWidth
              placeholder="/Users/name/Documents/ObsidianVault"
              helperText="Vollständiger Pfad zu deinem Obsidian Vault Ordner"
              disabled={adding}
            />
          </Box>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setAddDialogOpen(false)} disabled={adding}>
            Abbrechen
          </Button>
          <Button
            onClick={handleAddVault}
            variant="contained"
            disabled={adding || !newVaultName.trim() || !newVaultPath.trim()}
            startIcon={adding ? <CircularProgress size={20} /> : <AddIcon />}
          >
            {adding ? 'Wird hinzugefügt...' : 'Hinzufügen'}
          </Button>
        </DialogActions>
      </Dialog>
    </Container>
  );
};
