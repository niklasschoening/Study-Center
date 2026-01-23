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
  Stack
} from '@mui/material';
import {
  Add as AddIcon,
  Delete as DeleteIcon,
  Folder as FolderIcon,
  Refresh as RefreshIcon,
  Backup as BackupIcon
} from '@mui/icons-material';
import { BackendService } from '@services/BackendService';
import { Vault } from '@models';

export const VaultsPage: React.FC = () => {
  const [vaults, setVaults] = useState<Vault[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);
  const [success, setSuccess] = useState<string | null>(null);

  // Add vault dialog
  const [addDialogOpen, setAddDialogOpen] = useState(false);
  const [newVaultName, setNewVaultName] = useState('');
  const [newVaultPath, setNewVaultPath] = useState('');
  const [adding, setAdding] = useState(false);

  // Backup state
  const [backupInProgress, setBackupInProgress] = useState(false);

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

  useEffect(() => {
    loadVaults();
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

  const formatDate = (dateStr: string): string => {
    return new Date(dateStr).toLocaleDateString('de-DE', {
      day: '2-digit',
      month: '2-digit',
      year: 'numeric',
      hour: '2-digit',
      minute: '2-digit'
    });
  };

  return (
    <Container maxWidth="md" sx={{ py: 4 }}>
      <Typography variant="h4" component="h1" fontWeight="bold" gutterBottom>
        Vault-Verwaltung
      </Typography>
      <Typography variant="body1" color="text.secondary" paragraph>
        Verwalte deine Obsidian Vaults. Vaults sind die Ordner, in denen deine Markdown-Notizen gespeichert sind.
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
          <Box sx={{ p: 2, bgcolor: 'background.paper', borderTop: 1, borderColor: 'divider' }}>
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
