import React, { useState, useEffect } from 'react';
import {
  Dialog,
  DialogTitle,
  DialogContent,
  DialogActions,
  Button,
  TextField,
  FormControl,
  InputLabel,
  Select,
  MenuItem,
  Box,
  Alert,
  CircularProgress
} from '@mui/material';
import { Add as AddIcon } from '@mui/icons-material';
import { BackendService } from '@services/BackendService';
import { Module } from '@models';

interface NewNoteDialogProps {
  open: boolean;
  onClose: () => void;
  modules?: Module[];
  onNoteCreated?: (path: string) => void;
}

const TEMPLATES = [
  { id: 'standard', name: 'Standard' },
  { id: 'vorlesung', name: 'Vorlesung' },
  { id: 'uebung', name: 'Übung' },
  { id: 'zusammenfassung', name: 'Zusammenfassung' }
];

export const NewNoteDialog: React.FC<NewNoteDialogProps> = ({
  open,
  onClose,
  modules: modulesProp,
  onNoteCreated
}) => {
  const [modules, setModules] = useState<Module[]>(modulesProp || []);
  const [selectedModule, setSelectedModule] = useState('');
  const [title, setTitle] = useState('');
  const [template, setTemplate] = useState('standard');
  const [loading, setLoading] = useState(false);
  const [loadingModules, setLoadingModules] = useState(false);
  const [error, setError] = useState<string | null>(null);

  // Fetch modules when dialog opens if not provided
  useEffect(() => {
    if (open) {
      if (modulesProp && modulesProp.length > 0) {
        setModules(modulesProp);
        setSelectedModule(modulesProp[0].name);
      } else {
        // Fetch modules from backend
        setLoadingModules(true);
        BackendService.getModules()
          .then((fetchedModules) => {
            setModules(fetchedModules);
            if (fetchedModules.length > 0) {
              setSelectedModule(fetchedModules[0].name);
            }
          })
          .catch((err) => {
            console.error('Failed to fetch modules:', err);
            setError('Konnte Fächer nicht laden');
          })
          .finally(() => {
            setLoadingModules(false);
          });
      }
      setTitle('');
      setTemplate('standard');
      setError(null);
    }
  }, [open, modulesProp]);

  const handleCreate = async () => {
    if (!selectedModule || !title.trim()) {
      setError('Bitte wähle ein Fach und gib einen Titel ein');
      return;
    }

    setLoading(true);
    setError(null);

    try {
      const result = await BackendService.createNote(selectedModule, title, template);

      if (onNoteCreated) {
        onNoteCreated(result.path);
      }

      onClose();
    } catch (err) {
      console.error('Failed to create note:', err);
      setError('Fehler beim Erstellen der Notiz. Ist ein Vault konfiguriert?');
    } finally {
      setLoading(false);
    }
  };

  const handleKeyDown = (e: React.KeyboardEvent) => {
    if (e.key === 'Enter' && !e.shiftKey) {
      e.preventDefault();
      handleCreate();
    }
  };

  return (
    <Dialog open={open} onClose={onClose} maxWidth="sm" fullWidth>
      <DialogTitle>Neuer Aufschrieb</DialogTitle>
      <DialogContent>
        <Box sx={{ pt: 1, display: 'flex', flexDirection: 'column', gap: 2 }}>
          {error && (
            <Alert severity="error" onClose={() => setError(null)}>
              {error}
            </Alert>
          )}

          <FormControl fullWidth>
            <InputLabel>Fach</InputLabel>
            <Select
              value={selectedModule}
              label="Fach"
              onChange={(e) => setSelectedModule(e.target.value)}
              disabled={loading || loadingModules}
            >
              {loadingModules ? (
                <MenuItem value="" disabled>
                  <CircularProgress size={20} sx={{ mr: 1 }} />
                  Lade Fächer...
                </MenuItem>
              ) : modules.length === 0 ? (
                <MenuItem value="" disabled>
                  Keine Fächer verfügbar
                </MenuItem>
              ) : (
                modules.map((module) => (
                  <MenuItem key={module.name} value={module.name}>
                    {module.name}
                  </MenuItem>
                ))
              )}
            </Select>
          </FormControl>

          <TextField
            label="Titel"
            value={title}
            onChange={(e) => setTitle(e.target.value)}
            onKeyDown={handleKeyDown}
            fullWidth
            autoFocus
            disabled={loading}
            placeholder="z.B. Vorlesung 5 - Integrale"
          />

          <FormControl fullWidth>
            <InputLabel>Template</InputLabel>
            <Select
              value={template}
              label="Template"
              onChange={(e) => setTemplate(e.target.value)}
              disabled={loading}
            >
              {TEMPLATES.map((t) => (
                <MenuItem key={t.id} value={t.id}>
                  {t.name}
                </MenuItem>
              ))}
            </Select>
          </FormControl>
        </Box>
      </DialogContent>
      <DialogActions>
        <Button onClick={onClose} disabled={loading}>
          Abbrechen
        </Button>
        <Button
          onClick={handleCreate}
          variant="contained"
          startIcon={loading ? <CircularProgress size={20} /> : <AddIcon />}
          disabled={loading || loadingModules || !selectedModule || !title.trim()}
        >
          {loading ? 'Erstelle...' : 'Erstellen'}
        </Button>
      </DialogActions>
    </Dialog>
  );
};
