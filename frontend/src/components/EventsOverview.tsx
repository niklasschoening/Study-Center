import React, { useState, useEffect } from 'react';
import {
  Container,
  Typography,
  Box,
  Paper,
  List,
  ListItem,
  ListItemText,
  ListItemIcon,
  Button,
  Stack,
  CircularProgress,
  Alert,
  IconButton,
  Divider,
  Chip,
  Dialog,
  DialogTitle,
  DialogContent,
  DialogActions,
  TextField,
  FormControl,
  InputLabel,
  Select,
  MenuItem
} from '@mui/material';
import {
  Event as EventIcon,
  Add as AddIcon,
  Refresh as RefreshIcon,
  OpenInNew as OpenIcon,
  CalendarMonth as CalendarIcon,
  Delete as DeleteIcon
} from '@mui/icons-material';
import { BackendService } from '@services/BackendService';
import { Event, Module } from '@models';

export const EventsOverview: React.FC = () => {
  const [events, setEvents] = useState<Event[]>([]);
  const [modules, setModules] = useState<Module[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);

  // Dialog state
  const [dialogOpen, setDialogOpen] = useState(false);
  const [creating, setCreating] = useState(false);
  const [newEvent, setNewEvent] = useState({
    title: '',
    category: '',
    date: '',
    time: '',
    duration: 60
  });

  const loadData = async () => {
    setLoading(true);
    setError(null);
    try {
      const [eventsData, modulesData] = await Promise.all([
        BackendService.getEvents(),
        BackendService.getModules()
      ]);
      setEvents(eventsData);
      setModules(modulesData);
    } catch (err) {
      console.error('Failed to load events:', err);
      setError('Fehler beim Laden der Termine');
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {
    loadData();
  }, []);

  const handleOpenSource = async (filePath: string) => {
    try {
      await BackendService.openInObsidian(filePath);
    } catch (err) {
      console.error('Failed to open file:', err);
    }
  };

  const handleDeleteEvent = async (event: Event) => {
    if (!window.confirm(`Termin "${event.title}" wirklich löschen?`)) {
      return;
    }
    try {
      await BackendService.deleteEvent(
        event.id,
        event.sourceFile,
        event.lineNumber || 0
      );
      loadData();
    } catch (err) {
      console.error('Failed to delete event:', err);
      setError('Fehler beim Löschen des Termins');
    }
  };

  const handleCreateEvent = async () => {
    if (!newEvent.title || !newEvent.category || !newEvent.date) {
      return;
    }

    setCreating(true);
    try {
      await BackendService.createEvent(
        newEvent.title,
        newEvent.category,
        `${newEvent.date}T${newEvent.time || '12:00'}`,
        newEvent.duration
      );
      setDialogOpen(false);
      setNewEvent({ title: '', category: '', date: '', time: '', duration: 60 });
      loadData();
    } catch (err) {
      console.error('Failed to create event:', err);
      setError('Fehler beim Erstellen des Termins');
    } finally {
      setCreating(false);
    }
  };

  const formatDateTime = (dateStr: string): string => {
    const date = new Date(dateStr);
    return date.toLocaleDateString('de-DE', {
      weekday: 'short',
      day: '2-digit',
      month: '2-digit',
      year: 'numeric',
      hour: '2-digit',
      minute: '2-digit'
    });
  };

  const isUpcoming = (dateStr: string): boolean => {
    return new Date(dateStr) >= new Date();
  };

  const upcomingEvents = events
    .filter(e => isUpcoming(e.startTime))
    .sort((a, b) => new Date(a.startTime).getTime() - new Date(b.startTime).getTime());

  const pastEvents = events
    .filter(e => !isUpcoming(e.startTime))
    .sort((a, b) => new Date(b.startTime).getTime() - new Date(a.startTime).getTime());

  if (loading) {
    return (
      <Box display="flex" justifyContent="center" alignItems="center" minHeight="60vh">
        <CircularProgress />
      </Box>
    );
  }

  return (
    <Container maxWidth="lg" sx={{ py: 4 }}>
      <Box mb={3}>
        <Stack direction="row" alignItems="center" justifyContent="space-between" mb={2}>
          <Typography variant="h4" component="h1" fontWeight="bold">
            <CalendarIcon sx={{ mr: 1, verticalAlign: 'middle' }} />
            Termine
          </Typography>
          <Stack direction="row" spacing={1}>
            <Button
              variant="contained"
              startIcon={<AddIcon />}
              onClick={() => setDialogOpen(true)}
            >
              Neuer Termin
            </Button>
            <Button
              variant="outlined"
              startIcon={<RefreshIcon />}
              onClick={loadData}
            >
              Aktualisieren
            </Button>
          </Stack>
        </Stack>

        {error && (
          <Alert severity="error" sx={{ mb: 2 }} onClose={() => setError(null)}>
            {error}
          </Alert>
        )}

        {/* Stats */}
        <Paper sx={{ p: 2, bgcolor: 'info.main', color: 'white', mb: 3 }}>
          <Stack direction="row" spacing={4}>
            <Box>
              <Typography variant="h5" fontWeight="bold">{upcomingEvents.length}</Typography>
              <Typography variant="body2">Bevorstehend</Typography>
            </Box>
            <Box>
              <Typography variant="h5" fontWeight="bold">{pastEvents.length}</Typography>
              <Typography variant="body2">Vergangen</Typography>
            </Box>
          </Stack>
        </Paper>
      </Box>

      {/* Upcoming Events */}
      <Paper sx={{ mb: 3 }}>
        <Box sx={{ p: 2, bgcolor: 'info.light' }}>
          <Typography variant="h6">
            Bevorstehende Termine ({upcomingEvents.length})
          </Typography>
        </Box>
        <List>
          {upcomingEvents.length === 0 ? (
            <ListItem>
              <ListItemText primary="Keine bevorstehenden Termine" />
            </ListItem>
          ) : (
            upcomingEvents.map((event, index) => (
              <React.Fragment key={event.id}>
                <ListItem
                  secondaryAction={
                    <Stack direction="row" spacing={0}>
                      <IconButton onClick={() => handleOpenSource(event.sourceFile)}>
                        <OpenIcon />
                      </IconButton>
                      <IconButton onClick={() => handleDeleteEvent(event)} color="error">
                        <DeleteIcon />
                      </IconButton>
                    </Stack>
                  }
                >
                  <ListItemIcon>
                    <EventIcon color="info" />
                  </ListItemIcon>
                  <ListItemText
                    primary={event.title}
                    secondary={`${formatDateTime(event.startTime)} | ${event.durationMinutes} Min`}
                  />
                  <Chip label={event.category} size="small" sx={{ mr: 8 }} />
                </ListItem>
                {index < upcomingEvents.length - 1 && <Divider />}
              </React.Fragment>
            ))
          )}
        </List>
      </Paper>

      {/* Past Events */}
      {pastEvents.length > 0 && (
        <Paper>
          <Box sx={{ p: 2, bgcolor: 'background.default' }}>
            <Typography variant="h6">
              Vergangene Termine ({pastEvents.length})
            </Typography>
          </Box>
          <List>
            {pastEvents.slice(0, 10).map((event, index) => (
              <React.Fragment key={event.id}>
                <ListItem sx={{ opacity: 0.7 }}>
                  <ListItemIcon>
                    <EventIcon color="disabled" />
                  </ListItemIcon>
                  <ListItemText
                    primary={event.title}
                    secondary={formatDateTime(event.startTime)}
                  />
                  <Chip label={event.category} size="small" variant="outlined" sx={{ mr: 2 }} />
                </ListItem>
                {index < Math.min(pastEvents.length, 10) - 1 && <Divider />}
              </React.Fragment>
            ))}
          </List>
        </Paper>
      )}

      {/* Create Event Dialog */}
      <Dialog open={dialogOpen} onClose={() => setDialogOpen(false)} maxWidth="sm" fullWidth>
        <DialogTitle>Neuen Termin erstellen</DialogTitle>
        <DialogContent>
          <Box sx={{ pt: 1, display: 'flex', flexDirection: 'column', gap: 2 }}>
            <TextField
              label="Titel"
              value={newEvent.title}
              onChange={(e) => setNewEvent({ ...newEvent, title: e.target.value })}
              fullWidth
              autoFocus
              disabled={creating}
            />
            <FormControl fullWidth disabled={creating}>
              <InputLabel>Modul/Kategorie</InputLabel>
              <Select
                value={newEvent.category}
                onChange={(e) => setNewEvent({ ...newEvent, category: e.target.value })}
                label="Modul/Kategorie"
              >
                {modules.map((m) => (
                  <MenuItem key={m.name} value={m.name}>{m.name}</MenuItem>
                ))}
              </Select>
            </FormControl>
            <TextField
              label="Datum"
              type="date"
              value={newEvent.date}
              onChange={(e) => setNewEvent({ ...newEvent, date: e.target.value })}
              fullWidth
              InputLabelProps={{ shrink: true }}
              disabled={creating}
            />
            <TextField
              label="Uhrzeit"
              type="time"
              value={newEvent.time}
              onChange={(e) => setNewEvent({ ...newEvent, time: e.target.value })}
              fullWidth
              InputLabelProps={{ shrink: true }}
              disabled={creating}
            />
            <TextField
              label="Dauer (Minuten)"
              type="number"
              value={newEvent.duration}
              onChange={(e) => setNewEvent({ ...newEvent, duration: parseInt(e.target.value) || 60 })}
              fullWidth
              disabled={creating}
            />
          </Box>
        </DialogContent>
        <DialogActions>
          <Button onClick={() => setDialogOpen(false)} disabled={creating}>
            Abbrechen
          </Button>
          <Button
            variant="contained"
            onClick={handleCreateEvent}
            disabled={creating || !newEvent.title || !newEvent.category || !newEvent.date}
            startIcon={creating ? <CircularProgress size={20} /> : <AddIcon />}
          >
            {creating ? 'Erstelle...' : 'Erstellen'}
          </Button>
        </DialogActions>
      </Dialog>
    </Container>
  );
};
