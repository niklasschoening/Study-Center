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
  MenuItem,
  Checkbox
} from '@mui/material';
import {
  CheckCircle as TaskDoneIcon,
  RadioButtonUnchecked as TaskOpenIcon,
  Add as AddIcon,
  Refresh as RefreshIcon,
  OpenInNew as OpenIcon,
  Assignment as TaskIcon,
  Delete as DeleteIcon
} from '@mui/icons-material';
import { BackendService } from '@services/BackendService';
import { Task, Module } from '@models';

export const TasksOverview: React.FC = () => {
  const [tasks, setTasks] = useState<Task[]>([]);
  const [modules, setModules] = useState<Module[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);

  // Dialog state
  const [dialogOpen, setDialogOpen] = useState(false);
  const [creating, setCreating] = useState(false);
  const [newTask, setNewTask] = useState({
    title: '',
    description: '',
    category: '',
    dueDate: ''
  });

  const loadData = async () => {
    setLoading(true);
    setError(null);
    try {
      const [tasksData, modulesData] = await Promise.all([
        BackendService.getTasks(),
        BackendService.getModules()
      ]);
      setTasks(tasksData);
      setModules(modulesData);
    } catch (err) {
      console.error('Failed to load tasks:', err);
      setError('Fehler beim Laden der Aufgaben');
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

  const handleToggleTask = async (task: Task) => {
    try {
      await BackendService.updateTaskStatus(
        task.id,
        !task.completed,
        task.sourceFile,
        task.lineNumber || 0
      );
      loadData();
    } catch (err) {
      console.error('Failed to update task:', err);
      setError('Fehler beim Aktualisieren der Aufgabe');
    }
  };

  const handleDeleteTask = async (task: Task) => {
    if (!window.confirm(`Aufgabe "${task.title}" wirklich löschen?`)) {
      return;
    }
    try {
      await BackendService.deleteTask(
        task.id,
        task.sourceFile,
        task.lineNumber || 0
      );
      loadData();
    } catch (err) {
      console.error('Failed to delete task:', err);
      setError('Fehler beim Löschen der Aufgabe');
    }
  };

  const handleCreateTask = async () => {
    if (!newTask.title || !newTask.category) {
      return;
    }

    setCreating(true);
    try {
      await BackendService.createTask(
        newTask.title,
        newTask.description,
        newTask.category,
        newTask.dueDate || undefined
      );
      setDialogOpen(false);
      setNewTask({ title: '', description: '', category: '', dueDate: '' });
      loadData();
    } catch (err) {
      console.error('Failed to create task:', err);
      setError('Fehler beim Erstellen der Aufgabe');
    } finally {
      setCreating(false);
    }
  };

  const formatDate = (dateStr: string): string => {
    if (!dateStr) return '';
    const date = new Date(dateStr);
    return date.toLocaleDateString('de-DE', {
      day: '2-digit',
      month: '2-digit',
      year: 'numeric'
    });
  };

  const isOverdue = (dueDate?: string): boolean => {
    if (!dueDate) return false;
    const today = new Date();
    today.setHours(0, 0, 0, 0);
    return new Date(dueDate) < today;
  };

  const openTasks = tasks
    .filter(t => !t.completed)
    .sort((a, b) => {
      // Sort by due date (tasks with due dates first, then by date)
      if (a.dueDate && !b.dueDate) return -1;
      if (!a.dueDate && b.dueDate) return 1;
      if (a.dueDate && b.dueDate) {
        return new Date(a.dueDate).getTime() - new Date(b.dueDate).getTime();
      }
      return 0;
    });

  const completedTasks = tasks.filter(t => t.completed);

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
            <TaskIcon sx={{ mr: 1, verticalAlign: 'middle' }} />
            Aufgaben
          </Typography>
          <Stack direction="row" spacing={1}>
            <Button
              variant="contained"
              startIcon={<AddIcon />}
              onClick={() => setDialogOpen(true)}
            >
              Neue Aufgabe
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
        <Paper sx={{ p: 2, bgcolor: 'warning.main', color: 'white', mb: 3 }}>
          <Stack direction="row" spacing={4}>
            <Box>
              <Typography variant="h5" fontWeight="bold">{openTasks.length}</Typography>
              <Typography variant="body2">Offen</Typography>
            </Box>
            <Box>
              <Typography variant="h5" fontWeight="bold">{completedTasks.length}</Typography>
              <Typography variant="body2">Erledigt</Typography>
            </Box>
            <Box>
              <Typography variant="h5" fontWeight="bold">
                {openTasks.filter(t => t.dueDate && isOverdue(t.dueDate)).length}
              </Typography>
              <Typography variant="body2">Überfällig</Typography>
            </Box>
          </Stack>
        </Paper>
      </Box>

      {/* Open Tasks */}
      <Paper sx={{ mb: 3 }}>
        <Box sx={{ p: 2, bgcolor: 'warning.light' }}>
          <Typography variant="h6">
            Offene Aufgaben ({openTasks.length})
          </Typography>
        </Box>
        <List>
          {openTasks.length === 0 ? (
            <ListItem>
              <ListItemText primary="Keine offenen Aufgaben" />
            </ListItem>
          ) : (
            openTasks.map((task, index) => (
              <React.Fragment key={task.id}>
                <ListItem
                  secondaryAction={
                    <Stack direction="row" spacing={0}>
                      <IconButton onClick={() => handleOpenSource(task.sourceFile)}>
                        <OpenIcon />
                      </IconButton>
                      <IconButton onClick={() => handleDeleteTask(task)} color="error">
                        <DeleteIcon />
                      </IconButton>
                    </Stack>
                  }
                >
                  <ListItemIcon>
                    <Checkbox
                      checked={false}
                      onChange={() => handleToggleTask(task)}
                      icon={<TaskOpenIcon color="warning" />}
                      checkedIcon={<TaskDoneIcon color="success" />}
                    />
                  </ListItemIcon>
                  <ListItemText
                    primary={task.title}
                    secondary={task.description}
                  />
                  <Stack direction="row" spacing={1} sx={{ mr: 8 }}>
                    <Chip label={task.category} size="small" />
                    {task.dueDate && (
                      <Chip
                        label={`Fällig: ${formatDate(task.dueDate)}`}
                        size="small"
                        color={isOverdue(task.dueDate) ? 'error' : 'default'}
                      />
                    )}
                  </Stack>
                </ListItem>
                {index < openTasks.length - 1 && <Divider />}
              </React.Fragment>
            ))
          )}
        </List>
      </Paper>

      {/* Completed Tasks */}
      {completedTasks.length > 0 && (
        <Paper>
          <Box sx={{ p: 2, bgcolor: 'success.light' }}>
            <Typography variant="h6">
              Erledigte Aufgaben ({completedTasks.length})
            </Typography>
          </Box>
          <List>
            {completedTasks.slice(0, 10).map((task, index) => (
              <React.Fragment key={task.id}>
                <ListItem sx={{ opacity: 0.7 }}>
                  <ListItemIcon>
                    <Checkbox
                      checked={true}
                      onChange={() => handleToggleTask(task)}
                      icon={<TaskOpenIcon />}
                      checkedIcon={<TaskDoneIcon color="success" />}
                    />
                  </ListItemIcon>
                  <ListItemText
                    primary={<s>{task.title}</s>}
                    secondary={task.description}
                  />
                  <Chip label={task.category} size="small" variant="outlined" sx={{ mr: 2 }} />
                </ListItem>
                {index < Math.min(completedTasks.length, 10) - 1 && <Divider />}
              </React.Fragment>
            ))}
          </List>
        </Paper>
      )}

      {/* Create Task Dialog */}
      <Dialog open={dialogOpen} onClose={() => setDialogOpen(false)} maxWidth="sm" fullWidth>
        <DialogTitle>Neue Aufgabe erstellen</DialogTitle>
        <DialogContent>
          <Box sx={{ pt: 1, display: 'flex', flexDirection: 'column', gap: 2 }}>
            <TextField
              label="Titel"
              value={newTask.title}
              onChange={(e) => setNewTask({ ...newTask, title: e.target.value })}
              fullWidth
              autoFocus
              disabled={creating}
            />
            <TextField
              label="Beschreibung (optional)"
              value={newTask.description}
              onChange={(e) => setNewTask({ ...newTask, description: e.target.value })}
              fullWidth
              multiline
              rows={2}
              disabled={creating}
            />
            <FormControl fullWidth disabled={creating}>
              <InputLabel>Modul/Kategorie</InputLabel>
              <Select
                value={newTask.category}
                onChange={(e) => setNewTask({ ...newTask, category: e.target.value })}
                label="Modul/Kategorie"
              >
                {modules.map((m) => (
                  <MenuItem key={m.name} value={m.name}>{m.name}</MenuItem>
                ))}
              </Select>
            </FormControl>
            <TextField
              label="Fälligkeitsdatum (optional)"
              type="date"
              value={newTask.dueDate}
              onChange={(e) => setNewTask({ ...newTask, dueDate: e.target.value })}
              fullWidth
              InputLabelProps={{ shrink: true }}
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
            onClick={handleCreateTask}
            disabled={creating || !newTask.title || !newTask.category}
            startIcon={creating ? <CircularProgress size={20} /> : <AddIcon />}
          >
            {creating ? 'Erstelle...' : 'Erstellen'}
          </Button>
        </DialogActions>
      </Dialog>
    </Container>
  );
};
