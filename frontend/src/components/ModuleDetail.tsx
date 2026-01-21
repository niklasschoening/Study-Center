import React, { useState, useEffect } from 'react';
import { useParams, useNavigate } from 'react-router-dom';
import {
  Container,
  Typography,
  Box,
  Tabs,
  Tab,
  Paper,
  List,
  ListItem,
  ListItemText,
  ListItemIcon,
  ListItemButton,
  Chip,
  Button,
  Stack,
  CircularProgress,
  Alert,
  IconButton,
  Divider,
  Checkbox,
  Dialog,
  DialogTitle,
  DialogContent,
  DialogActions,
  TextField,
  FormControlLabel,
  Radio,
  RadioGroup,
  Select,
  MenuItem,
  FormControl,
  InputLabel
} from '@mui/material';
import {
  ArrowBack as BackIcon,
  Description as NoteIcon,
  Functions as FormulaIcon,
  CheckCircle as TaskDoneIcon,
  RadioButtonUnchecked as TaskOpenIcon,
  Event as EventIcon,
  OpenInNew as OpenIcon,
  Refresh as RefreshIcon,
  Download as DownloadIcon,
  ExpandMore as ExpandMoreIcon,
  ExpandLess as ExpandLessIcon,
  Add as AddIcon
} from '@mui/icons-material';
import { BackendService } from '@services/BackendService';
import { FileMetadata, FileTreeEntry, Task, Event, Formula } from '@models';
import { FileTree } from './FileTree';

interface TabPanelProps {
  children?: React.ReactNode;
  index: number;
  value: number;
}

function TabPanel(props: TabPanelProps) {
  const { children, value, index, ...other } = props;
  return (
    <div
      role="tabpanel"
      hidden={value !== index}
      {...other}
    >
      {value === index && <Box sx={{ py: 3 }}>{children}</Box>}
    </div>
  );
}

export const ModuleDetail: React.FC = () => {
  const { moduleName } = useParams<{ moduleName: string }>();
  const navigate = useNavigate();
  const decodedModuleName = decodeURIComponent(moduleName || '');

  const [activeTab, setActiveTab] = useState(0);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);

  // Data states
  const [notes, setNotes] = useState<FileMetadata[]>([]);
  const [fileTree, setFileTree] = useState<FileTreeEntry | null>(null);
  const [tasks, setTasks] = useState<Task[]>([]);
  const [events, setEvents] = useState<Event[]>([]);
  const [formulas, setFormulas] = useState<Formula[]>([]);

  // Formula UI states
  const [expandedFormulas, setExpandedFormulas] = useState<Set<string>>(new Set());
  const [selectedFormulas, setSelectedFormulas] = useState<Set<string>>(new Set());
  const [formulaDialogOpen, setFormulaDialogOpen] = useState(false);
  const [collectionMode, setCollectionMode] = useState<'new' | 'existing'>('new');
  const [newCollectionName, setNewCollectionName] = useState('');
  const [existingCollections, setExistingCollections] = useState<{ name: string; path: string }[]>([]);
  const [selectedCollection, setSelectedCollection] = useState('');
  const [creatingCollection, setCreatingCollection] = useState(false);

  const loadData = async () => {
    if (!decodedModuleName) return;

    setLoading(true);
    setError(null);

    try {
      // Load notes, tasks, events, formulas and file tree for this module
      const [notesData, fileTreeData, tasksData, eventsData, formulasData] = await Promise.all([
        BackendService.getModuleNotes(decodedModuleName),
        BackendService.getModuleFileTree(decodedModuleName),
        BackendService.getTasks(decodedModuleName),
        BackendService.getEvents(decodedModuleName),
        BackendService.getModuleFormulas(decodedModuleName)
      ]);

      setNotes(notesData);
      setFileTree(fileTreeData);
      setTasks(tasksData);
      setEvents(eventsData);
      setFormulas(formulasData);

    } catch (err) {
      console.error('Failed to load module data:', err);
      setError('Fehler beim Laden der Daten');
      // Use mock data for development
      setNotes(getMockNotes(decodedModuleName));
      setFileTree(null);
      setTasks(getMockTasks(decodedModuleName));
      setEvents(getMockEvents(decodedModuleName));
      setFormulas([]);
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {
    loadData();
  }, [decodedModuleName]);

  const handleTabChange = (_: React.SyntheticEvent, newValue: number) => {
    setActiveTab(newValue);
  };

  const handleOpenInObsidian = async (filePath: string) => {
    try {
      await BackendService.openInObsidian(filePath);
    } catch (err) {
      console.error('Failed to open in Obsidian:', err);
    }
  };

  const handleFileTreeClick = async (file: FileTreeEntry) => {
    if (file.type === 'folder') return;

    // Open all files via backend (which handles Obsidian for .md and system apps for others)
    try {
      await BackendService.openInObsidian(file.path);
    } catch (err) {
      console.error('Failed to open file:', err);
    }
  };

  const handleExportModule = async () => {
    try {
      await BackendService.exportModule(decodedModuleName);
    } catch (err) {
      console.error('Failed to export module:', err);
    }
  };

  const handleExportFormulas = async () => {
    try {
      await BackendService.exportFormulas(decodedModuleName);
    } catch (err) {
      console.error('Failed to export formulas:', err);
    }
  };

  // Formula handlers
  const toggleFormulaExpanded = (formulaId: string) => {
    setExpandedFormulas(prev => {
      const next = new Set(prev);
      if (next.has(formulaId)) {
        next.delete(formulaId);
      } else {
        next.add(formulaId);
      }
      return next;
    });
  };

  const toggleFormulaSelected = (formulaId: string) => {
    setSelectedFormulas(prev => {
      const next = new Set(prev);
      if (next.has(formulaId)) {
        next.delete(formulaId);
      } else {
        next.add(formulaId);
      }
      return next;
    });
  };

  const selectAllFormulas = () => {
    if (selectedFormulas.size === formulas.length) {
      setSelectedFormulas(new Set());
    } else {
      setSelectedFormulas(new Set(formulas.map(f => f.id)));
    }
  };

  const openFormulaDialog = async () => {
    if (selectedFormulas.size === 0) {
      setSelectedFormulas(new Set(formulas.map(f => f.id)));
    }
    try {
      const collections = await BackendService.getFormulaCollections();
      setExistingCollections(collections);
    } catch {
      setExistingCollections([]);
    }
    setNewCollectionName(`Formelsammlung_${decodedModuleName}`);
    setFormulaDialogOpen(true);
  };

  const handleCreateCollection = async () => {
    if (selectedFormulas.size === 0) return;

    setCreatingCollection(true);
    try {
      const name = collectionMode === 'new' ? newCollectionName : undefined;
      const appendTo = collectionMode === 'existing' ? selectedCollection : undefined;

      const result = await BackendService.createFormulaCollection(
        name || '',
        Array.from(selectedFormulas),
        decodedModuleName,
        appendTo
      );

      setFormulaDialogOpen(false);
      await BackendService.openInObsidian(result.path);
    } catch (err) {
      console.error('Failed to create collection:', err);
    } finally {
      setCreatingCollection(false);
    }
  };

  const isFormulaLong = (content: string) => {
    return content.length > 200 || content.split('\n').length > 3;
  };

  const getFormulaPreview = (content: string) => {
    const lines = content.split('\n');
    if (lines.length > 3) {
      return lines.slice(0, 3).join('\n') + '...';
    }
    if (content.length > 200) {
      return content.substring(0, 200) + '...';
    }
    return content;
  };

  const formatDate = (dateStr: string): string => {
    const date = new Date(dateStr);
    return date.toLocaleDateString('de-DE', {
      day: '2-digit',
      month: '2-digit',
      year: 'numeric',
      hour: '2-digit',
      minute: '2-digit'
    });
  };

  const formatShortDate = (dateStr: string): string => {
    const date = new Date(dateStr);
    return date.toLocaleDateString('de-DE', {
      day: '2-digit',
      month: '2-digit'
    });
  };

  if (loading) {
    return (
      <Box display="flex" justifyContent="center" alignItems="center" minHeight="60vh">
        <CircularProgress />
      </Box>
    );
  }

  const openTasks = tasks.filter(t => !t.completed);
  const completedTasks = tasks.filter(t => t.completed);
  const upcomingEvents = events.sort((a, b) =>
    new Date(a.startTime).getTime() - new Date(b.startTime).getTime()
  );

  return (
    <Container maxWidth="lg" sx={{ py: 4 }}>
      {/* Header */}
      <Box mb={3}>
        <Stack direction="row" alignItems="center" spacing={2} mb={2}>
          <IconButton onClick={() => navigate('/')}>
            <BackIcon />
          </IconButton>
          <Typography variant="h4" component="h1" fontWeight="bold">
            {decodedModuleName}
          </Typography>
          <Box flexGrow={1} />
          <Stack direction="row" spacing={1}>
            <Button
              variant="outlined"
              startIcon={<DownloadIcon />}
              onClick={handleExportModule}
              size="small"
            >
              Export
            </Button>
            <Button
              variant="outlined"
              startIcon={<RefreshIcon />}
              onClick={loadData}
              size="small"
            >
              Aktualisieren
            </Button>
          </Stack>
        </Stack>

        {error && (
          <Alert severity="warning" sx={{ mb: 2 }}>
            {error} (Zeige Beispiel-Daten)
          </Alert>
        )}

        {/* Stats summary */}
        <Paper sx={{ p: 2, bgcolor: 'primary.main', color: 'white' }}>
          <Stack direction="row" spacing={4}>
            <Box>
              <Typography variant="h5" fontWeight="bold">{notes.length}</Typography>
              <Typography variant="body2">Notizen</Typography>
            </Box>
            <Box>
              <Typography variant="h5" fontWeight="bold">{openTasks.length}</Typography>
              <Typography variant="body2">Offene Aufgaben</Typography>
            </Box>
            <Box>
              <Typography variant="h5" fontWeight="bold">{upcomingEvents.length}</Typography>
              <Typography variant="body2">Termine</Typography>
            </Box>
          </Stack>
        </Paper>
      </Box>

      {/* Tabs */}
      <Paper sx={{ mb: 3 }}>
        <Tabs value={activeTab} onChange={handleTabChange}>
          <Tab label={`Notizen (${notes.length})`} />
          <Tab label="Formelsammlung" />
          <Tab label={`Aufgaben (${openTasks.length})`} />
          <Tab label={`Termine (${upcomingEvents.length})`} />
        </Tabs>
      </Paper>

      {/* Tab Panels */}
      <TabPanel value={activeTab} index={0}>
        {/* File Tree View */}
        <Paper>
          {fileTree ? (
            <FileTree
              tree={fileTree}
              onFileClick={handleFileTreeClick}
              hideSystemFiles={true}
            />
          ) : (
            <List>
              {notes.length === 0 ? (
                <ListItem>
                  <ListItemText primary="Keine Notizen vorhanden" />
                </ListItem>
              ) : (
                notes.map((note, index) => (
                  <React.Fragment key={note.path}>
                    <ListItemButton onClick={() => handleOpenInObsidian(note.path)}>
                      <ListItemIcon>
                        <NoteIcon color="primary" />
                      </ListItemIcon>
                      <ListItemText
                        primary={note.filename.replace('.md', '')}
                        secondary={`Aktualisiert: ${formatDate(note.modified_date)}`}
                      />
                      <IconButton size="small">
                        <OpenIcon fontSize="small" />
                      </IconButton>
                    </ListItemButton>
                    {index < notes.length - 1 && <Divider />}
                  </React.Fragment>
                ))
              )}
            </List>
          )}
        </Paper>
      </TabPanel>

      <TabPanel value={activeTab} index={1}>
        {/* Formula Collection */}
        {formulas.length === 0 ? (
          <Paper sx={{ p: 3, textAlign: 'center' }}>
            <FormulaIcon sx={{ fontSize: 60, color: 'text.secondary', mb: 2 }} />
            <Typography variant="h6" gutterBottom>
              Keine Formeln gefunden
            </Typography>
            <Typography variant="body2" color="text.secondary" paragraph>
              Füge Formeln in deinen Notizen hinzu mit dem Format:
              <br />
              <code>#Formula</code>
              <br />
              [Formel-Inhalt]
              <br />
              <code>----</code>
            </Typography>
          </Paper>
        ) : (
          <Stack spacing={2}>
            {/* Actions */}
            <Paper sx={{ p: 2 }}>
              <Stack direction="row" spacing={2} alignItems="center">
                <FormControlLabel
                  control={
                    <Checkbox
                      checked={selectedFormulas.size === formulas.length}
                      indeterminate={selectedFormulas.size > 0 && selectedFormulas.size < formulas.length}
                      onChange={selectAllFormulas}
                    />
                  }
                  label={`${selectedFormulas.size} von ${formulas.length} ausgewählt`}
                />
                <Box flexGrow={1} />
                <Button
                  variant="contained"
                  startIcon={<AddIcon />}
                  onClick={openFormulaDialog}
                  disabled={selectedFormulas.size === 0}
                >
                  Formelsammlung erstellen
                </Button>
                <Button
                  variant="outlined"
                  startIcon={<DownloadIcon />}
                  onClick={handleExportFormulas}
                >
                  Export
                </Button>
              </Stack>
            </Paper>

            {/* Formula List */}
            <Paper>
              <List disablePadding>
                {formulas.map((formula, index) => {
                  const isLong = isFormulaLong(formula.content);
                  const isExpanded = expandedFormulas.has(formula.id);
                  const isSelected = selectedFormulas.has(formula.id);

                  return (
                    <React.Fragment key={formula.id}>
                      <ListItem
                        sx={{ alignItems: 'flex-start', py: 2 }}
                        secondaryAction={
                          isLong ? (
                            <IconButton onClick={() => toggleFormulaExpanded(formula.id)}>
                              {isExpanded ? <ExpandLessIcon /> : <ExpandMoreIcon />}
                            </IconButton>
                          ) : null
                        }
                      >
                        <ListItemIcon sx={{ mt: 0 }}>
                          <Checkbox
                            checked={isSelected}
                            onChange={() => toggleFormulaSelected(formula.id)}
                          />
                        </ListItemIcon>
                        <ListItemText
                          primary={
                            <Box sx={{ fontFamily: 'monospace', fontSize: '0.9rem', whiteSpace: 'pre-wrap' }}>
                              {isLong && !isExpanded ? getFormulaPreview(formula.content) : formula.content}
                            </Box>
                          }
                          secondary={
                            <Typography variant="caption" color="text.secondary" sx={{ mt: 1, display: 'block' }}>
                              Quelle: {formula.sourceFile} (Zeile {formula.lineNumber})
                            </Typography>
                          }
                        />
                      </ListItem>
                      {index < formulas.length - 1 && <Divider />}
                    </React.Fragment>
                  );
                })}
              </List>
            </Paper>
          </Stack>
        )}

        {/* Formula Collection Dialog */}
        <Dialog open={formulaDialogOpen} onClose={() => setFormulaDialogOpen(false)} maxWidth="sm" fullWidth>
          <DialogTitle>Formelsammlung erstellen</DialogTitle>
          <DialogContent>
            <Typography variant="body2" color="text.secondary" sx={{ mb: 2 }}>
              {selectedFormulas.size} Formel(n) ausgewählt
            </Typography>

            <RadioGroup
              value={collectionMode}
              onChange={(e) => setCollectionMode(e.target.value as 'new' | 'existing')}
            >
              <FormControlLabel
                value="new"
                control={<Radio />}
                label="Neue Formelsammlung erstellen"
              />
              {collectionMode === 'new' && (
                <TextField
                  fullWidth
                  label="Name der Sammlung"
                  value={newCollectionName}
                  onChange={(e) => setNewCollectionName(e.target.value)}
                  sx={{ ml: 4, mb: 2, width: 'calc(100% - 32px)' }}
                />
              )}

              <FormControlLabel
                value="existing"
                control={<Radio />}
                label="Zu bestehender Sammlung hinzufügen"
                disabled={existingCollections.length === 0}
              />
              {collectionMode === 'existing' && existingCollections.length > 0 && (
                <FormControl fullWidth sx={{ ml: 4, mb: 2, width: 'calc(100% - 32px)' }}>
                  <InputLabel>Sammlung auswählen</InputLabel>
                  <Select
                    value={selectedCollection}
                    onChange={(e) => setSelectedCollection(e.target.value)}
                    label="Sammlung auswählen"
                  >
                    {existingCollections.map((col) => (
                      <MenuItem key={col.path} value={col.path}>
                        {col.name}
                      </MenuItem>
                    ))}
                  </Select>
                </FormControl>
              )}
            </RadioGroup>
          </DialogContent>
          <DialogActions>
            <Button onClick={() => setFormulaDialogOpen(false)} disabled={creatingCollection}>
              Abbrechen
            </Button>
            <Button
              variant="contained"
              onClick={handleCreateCollection}
              disabled={creatingCollection || (collectionMode === 'new' && !newCollectionName.trim()) || (collectionMode === 'existing' && !selectedCollection)}
              startIcon={creatingCollection ? <CircularProgress size={20} /> : <FormulaIcon />}
            >
              {creatingCollection ? 'Erstelle...' : 'Erstellen & öffnen'}
            </Button>
          </DialogActions>
        </Dialog>
      </TabPanel>

      <TabPanel value={activeTab} index={2}>
        {/* Tasks */}
        <Stack spacing={3}>
          {/* Open Tasks */}
          <Paper>
            <Box sx={{ p: 2, bgcolor: 'warning.light' }}>
              <Typography variant="h6">
                Offen ({openTasks.length})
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
                    <ListItem>
                      <ListItemIcon>
                        <TaskOpenIcon color="warning" />
                      </ListItemIcon>
                      <ListItemText
                        primary={task.title}
                        secondary={task.description}
                      />
                      {task.dueDate && (
                        <Chip
                          label={`Fällig: ${formatShortDate(task.dueDate)}`}
                          size="small"
                          color="warning"
                        />
                      )}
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
                  Erledigt ({completedTasks.length})
                </Typography>
              </Box>
              <List>
                {completedTasks.map((task, index) => (
                  <React.Fragment key={task.id}>
                    <ListItem sx={{ opacity: 0.7 }}>
                      <ListItemIcon>
                        <TaskDoneIcon color="success" />
                      </ListItemIcon>
                      <ListItemText
                        primary={<s>{task.title}</s>}
                        secondary={task.description}
                      />
                    </ListItem>
                    {index < completedTasks.length - 1 && <Divider />}
                  </React.Fragment>
                ))}
              </List>
            </Paper>
          )}
        </Stack>
      </TabPanel>

      <TabPanel value={activeTab} index={3}>
        {/* Events */}
        <Paper>
          <List>
            {upcomingEvents.length === 0 ? (
              <ListItem>
                <ListItemText primary="Keine Termine vorhanden" />
              </ListItem>
            ) : (
              upcomingEvents.map((event, index) => (
                <React.Fragment key={event.id}>
                  <ListItem>
                    <ListItemIcon>
                      <EventIcon color="info" />
                    </ListItemIcon>
                    <ListItemText
                      primary={event.title}
                      secondary={`${formatDate(event.startTime)} • ${event.durationMinutes} Min`}
                    />
                    <Chip
                      label={formatShortDate(event.startTime)}
                      color="info"
                      size="small"
                    />
                  </ListItem>
                  {index < upcomingEvents.length - 1 && <Divider />}
                </React.Fragment>
              ))
            )}
          </List>
        </Paper>
      </TabPanel>
    </Container>
  );
};

// Mock data functions for development
function getMockNotes(moduleName: string): FileMetadata[] {
  return [
    {
      path: `${moduleName}/Grundlagen.md`,
      filename: 'Grundlagen.md',
      size: 2048,
      modified_date: '2025-01-10T14:30:00Z',
      module: moduleName
    },
    {
      path: `${moduleName}/Kapitel_1.md`,
      filename: 'Kapitel_1.md',
      size: 3500,
      modified_date: '2025-01-09T10:00:00Z',
      module: moduleName
    },
    {
      path: `${moduleName}/Übungen.md`,
      filename: 'Übungen.md',
      size: 1500,
      modified_date: '2025-01-08T16:45:00Z',
      module: moduleName
    }
  ];
}

function getMockTasks(moduleName: string): Task[] {
  return [
    {
      id: '1',
      title: 'Übungsblatt 3 lösen',
      description: 'Aufgaben 1-5',
      category: moduleName,
      dueDate: '2025-01-15',
      completed: false,
      sourceFile: `${moduleName}/Übungen.md`
    },
    {
      id: '2',
      title: 'Zusammenfassung schreiben',
      description: 'Kapitel 1-3',
      category: moduleName,
      completed: false,
      sourceFile: `${moduleName}/Grundlagen.md`
    },
    {
      id: '3',
      title: 'Altklausuren durcharbeiten',
      description: '',
      category: moduleName,
      completed: true,
      sourceFile: `${moduleName}/Klausurvorbereitung.md`
    }
  ];
}

function getMockEvents(moduleName: string): Event[] {
  return [
    {
      id: '1',
      title: 'Klausur',
      category: moduleName,
      startTime: '2025-01-20T10:00:00',
      durationMinutes: 120,
      sourceFile: `${moduleName}/Termine.md`
    },
    {
      id: '2',
      title: 'Tutorium',
      category: moduleName,
      startTime: '2025-01-16T14:00:00',
      durationMinutes: 90,
      sourceFile: `${moduleName}/Termine.md`
    }
  ];
}
