import React, { useState, useEffect } from 'react';
import {
  Container,
  Grid,
  Typography,
  Box,
  CircularProgress,
  Alert,
  Button,
  Paper,
  Stack
} from '@mui/material';
import {
  Add as AddIcon,
  Refresh as RefreshIcon
} from '@mui/icons-material';
import { useNavigate } from 'react-router-dom';
import { ModuleCard } from './ModuleCard';
import { NewNoteDialog } from './NewNoteDialog';
import { BackendService } from '@services/BackendService';
import { Module } from '@models';
import { colors } from '../theme';

export const Dashboard: React.FC = () => {
  const navigate = useNavigate();
  const [modules, setModules] = useState<Module[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);
  const [newNoteDialogOpen, setNewNoteDialogOpen] = useState(false);

  const loadModules = async () => {
    setLoading(true);
    setError(null);
    try {
      const data = await BackendService.getModules();
      setModules(data);
    } catch (err) {
      console.error('Failed to load modules:', err);
      setError('Fehler beim Laden der Fächer. Stelle sicher, dass das Backend läuft.');
      // For development: Show mock data if backend is not available
      setModules(getMockModules());
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {
    loadModules();
  }, []);

  const handleModuleClick = (moduleName: string) => {
    navigate(`/module/${encodeURIComponent(moduleName)}`);
  };

  const handleOpenFormulas = async (moduleName: string) => {
    try {
      const result = await BackendService.generateFormulas(moduleName);
      await BackendService.openInObsidian(result.path);
    } catch (err) {
      console.error('Failed to open formulas:', err);
    }
  };

  const handleNewNote = () => {
    setNewNoteDialogOpen(true);
  };

  const handleNoteCreated = (path: string) => {
    console.log('Note created:', path);
    // Reload modules to reflect the new note
    loadModules();
  };

  if (loading) {
    return (
      <Box
        display="flex"
        justifyContent="center"
        alignItems="center"
        minHeight="80vh"
      >
        <CircularProgress size={60} />
      </Box>
    );
  }

  return (
    <Container maxWidth="lg" sx={{ py: 4 }}>
      {/* Header */}
      <Box mb={4}>
        <Stack direction="row" justifyContent="space-between" alignItems="center" mb={2}>
          <Typography variant="h3" component="h1" fontWeight="bold">
            Dashboard
          </Typography>
          <Stack direction="row" spacing={2}>
            <Button
              variant="outlined"
              startIcon={<RefreshIcon />}
              onClick={loadModules}
            >
              Aktualisieren
            </Button>
            <Button
              variant="contained"
              startIcon={<AddIcon />}
              onClick={handleNewNote}
            >
              Neuer Aufschrieb
            </Button>
          </Stack>
        </Stack>

        {/* Stats Summary */}
        <Paper sx={{ p: 2, backgroundColor: 'primary.main', color: 'white' }}>
          <Stack direction="row" spacing={4}>
            <Box>
              <Typography variant="h4" fontWeight="bold">
                {modules.length}
              </Typography>
              <Typography variant="body2">Fächer</Typography>
            </Box>
            <Box>
              <Typography variant="h4" fontWeight="bold">
                {modules.reduce((sum, m) => sum + m.noteCount, 0)}
              </Typography>
              <Typography variant="body2">Notizen</Typography>
            </Box>
            <Box>
              <Typography variant="h4" fontWeight="bold">
                {modules.reduce((sum, m) => sum + m.openTaskCount, 0)}
              </Typography>
              <Typography variant="body2">Offene Aufgaben</Typography>
            </Box>
          </Stack>
        </Paper>
      </Box>

      {/* Error Alert */}
      {error && (
        <Alert severity="warning" sx={{ mb: 3 }}>
          {error} (Zeige Beispiel-Daten)
        </Alert>
      )}

      {/* Module Grid */}
      {modules.length === 0 ? (
        <Box textAlign="center" py={8}>
          <Typography variant="h5" color="text.secondary" gutterBottom>
            Noch keine Fächer vorhanden
          </Typography>
          <Typography variant="body1" color="text.secondary" paragraph>
            Füge ein Vault hinzu, um loszulegen
          </Typography>
          <Button
            variant="contained"
            onClick={() => navigate('/settings')}
          >
            Zu den Einstellungen
          </Button>
        </Box>
      ) : (
        <Grid container spacing={3}>
          {modules.map((module) => (
            <Grid size={{ xs: 12, sm: 6, md: 4 }} key={module.name}>
              <ModuleCard
                module={module}
                onClick={() => handleModuleClick(module.name)}
                onOpenFormulas={() => handleOpenFormulas(module.name)}
              />
            </Grid>
          ))}
        </Grid>
      )}

      {/* New Note Dialog */}
      <NewNoteDialog
        open={newNoteDialogOpen}
        onClose={() => setNewNoteDialogOpen(false)}
        modules={modules}
        onNoteCreated={handleNoteCreated}
      />
    </Container>
  );
};

// Mock data for development/testing
function getMockModules(): Module[] {
  return [
    {
      name: 'Mathematik',
      noteCount: 23,
      openTaskCount: 5,
      nextEvent: {
        id: '1',
        title: 'Klausur Lineare Algebra',
        category: 'Mathematik',
        startTime: '2025-01-20T10:00:00',
        durationMinutes: 120,
        sourceFile: 'Mathe/Klausurvorbereitung.md'
      },
      lastUpdated: '2025-01-10T15:30:00',
      color: colors.primary.main
    },
    {
      name: 'Physik',
      noteCount: 15,
      openTaskCount: 3,
      nextEvent: {
        id: '2',
        title: 'Übung Mechanik',
        category: 'Physik',
        startTime: '2025-01-15T14:00:00',
        durationMinutes: 90,
        sourceFile: 'Physik/Übungen.md'
      },
      lastUpdated: '2025-01-09T12:00:00',
      color: colors.secondary.main
    },
    {
      name: 'Programmieren',
      noteCount: 18,
      openTaskCount: 7,
      lastUpdated: '2025-01-11T09:15:00',
      color: colors.primary.light
    }
  ];
}
