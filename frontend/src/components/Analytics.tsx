import React, { useState, useEffect } from 'react';
import {
  Container,
  Typography,
  Box,
  Paper,
  Grid,
  CircularProgress,
  Alert
} from '@mui/material';
import {
  BarChart,
  Bar,
  XAxis,
  YAxis,
  CartesianGrid,
  Tooltip,
  ResponsiveContainer,
  PieChart,
  Pie,
  Cell,
  LineChart,
  Line,
  Legend
} from 'recharts';
import { BackendService, AnalyticsData } from '@services/BackendService';
import { colors } from '../theme';

const COLORS = colors.chart;

export const Analytics: React.FC = () => {
  const [data, setData] = useState<AnalyticsData | null>(null);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);

  useEffect(() => {
    loadAnalytics();
  }, []);

  const loadAnalytics = async () => {
    setLoading(true);
    setError(null);
    try {
      const analyticsData = await BackendService.getAnalytics();
      setData(analyticsData);
    } catch (err) {
      console.error('Failed to load analytics:', err);
      setError('Fehler beim Laden der Statistiken');
      // Use mock data for development
      setData(getMockAnalytics());
    } finally {
      setLoading(false);
    }
  };

  if (loading) {
    return (
      <Box display="flex" justifyContent="center" alignItems="center" minHeight="80vh">
        <CircularProgress size={60} />
      </Box>
    );
  }

  if (!data) {
    return (
      <Container maxWidth="lg" sx={{ py: 4 }}>
        <Alert severity="error">Keine Daten verfügbar</Alert>
      </Container>
    );
  }

  const taskPieData = [
    { name: 'Erledigt', value: data.taskStats.completed },
    { name: 'Offen', value: data.taskStats.pending }
  ];

  const completionRate = data.taskStats.completed + data.taskStats.pending > 0
    ? Math.round((data.taskStats.completed / (data.taskStats.completed + data.taskStats.pending)) * 100)
    : 0;

  return (
    <Container maxWidth="lg" sx={{ py: 4 }}>
      <Typography variant="h4" component="h1" fontWeight="bold" gutterBottom>
        Statistiken & Analytics
      </Typography>

      {error && (
        <Alert severity="warning" sx={{ mb: 3 }}>
          {error} (Zeige Beispiel-Daten)
        </Alert>
      )}

      {/* Summary Cards */}
      <Grid container spacing={3} sx={{ mb: 4 }}>
        <Grid size={{ xs: 12, sm: 4 }}>
          <Paper sx={{ p: 3, textAlign: 'center', bgcolor: 'primary.main', color: 'white' }}>
            <Typography variant="h3" fontWeight="bold">{data.totalNotes}</Typography>
            <Typography variant="body1">Notizen</Typography>
          </Paper>
        </Grid>
        <Grid size={{ xs: 12, sm: 4 }}>
          <Paper sx={{ p: 3, textAlign: 'center', bgcolor: 'warning.main', color: 'white' }}>
            <Typography variant="h3" fontWeight="bold">{data.totalTasks}</Typography>
            <Typography variant="body1">Aufgaben</Typography>
          </Paper>
        </Grid>
        <Grid size={{ xs: 12, sm: 4 }}>
          <Paper sx={{ p: 3, textAlign: 'center', bgcolor: 'info.main', color: 'white' }}>
            <Typography variant="h3" fontWeight="bold">{data.totalEvents}</Typography>
            <Typography variant="body1">Termine</Typography>
          </Paper>
        </Grid>
      </Grid>

      {/* Charts Grid */}
      <Grid container spacing={3}>
        {/* Notes by Module - Bar Chart */}
        <Grid size={{ xs: 12, md: 8 }}>
          <Paper sx={{ p: 3 }}>
            <Typography variant="h6" gutterBottom>
              Notizen pro Fach
            </Typography>
            <Box sx={{ height: 300 }}>
              <ResponsiveContainer width="100%" height="100%">
                <BarChart data={data.notesByModule}>
                  <CartesianGrid strokeDasharray="3 3" stroke="rgba(255,255,255,0.1)" />
                  <XAxis dataKey="module" />
                  <YAxis />
                  <Tooltip />
                  <Bar dataKey="count" fill={colors.primary.main}>
                    {data.notesByModule.map((_, index) => (
                      <Cell key={`cell-${index}`} fill={COLORS[index % COLORS.length]} />
                    ))}
                  </Bar>
                </BarChart>
              </ResponsiveContainer>
            </Box>
          </Paper>
        </Grid>

        {/* Task Completion - Pie Chart */}
        <Grid size={{ xs: 12, md: 4 }}>
          <Paper sx={{ p: 3 }}>
            <Typography variant="h6" gutterBottom>
              Aufgaben-Status
            </Typography>
            <Box sx={{ height: 300, display: 'flex', flexDirection: 'column', alignItems: 'center' }}>
              <ResponsiveContainer width="100%" height="80%">
                <PieChart>
                  <Pie
                    data={taskPieData}
                    cx="50%"
                    cy="50%"
                    innerRadius={60}
                    outerRadius={80}
                    paddingAngle={5}
                    dataKey="value"
                    label={({ name, value }) => `${name}: ${value}`}
                  >
                    <Cell fill={colors.primary.main} />
                    <Cell fill={colors.secondary.main} />
                  </Pie>
                  <Tooltip />
                </PieChart>
              </ResponsiveContainer>
              <Typography variant="h4" fontWeight="bold" color="primary">
                {completionRate}%
              </Typography>
              <Typography variant="body2" color="text.secondary">
                Abschlussrate
              </Typography>
            </Box>
          </Paper>
        </Grid>

        {/* Notes Over Time - Line Chart */}
        <Grid size={{ xs: 12 }}>
          <Paper sx={{ p: 3 }}>
            <Typography variant="h6" gutterBottom>
              Notizen im Zeitverlauf
            </Typography>
            <Box sx={{ height: 300 }}>
              <ResponsiveContainer width="100%" height="100%">
                <LineChart data={data.notesOverTime}>
                  <CartesianGrid strokeDasharray="3 3" stroke="rgba(255,255,255,0.1)" />
                  <XAxis dataKey="date" />
                  <YAxis />
                  <Tooltip />
                  <Legend />
                  <Line
                    type="monotone"
                    dataKey="count"
                    stroke={colors.primary.main}
                    strokeWidth={2}
                    dot={{ fill: colors.primary.main }}
                    name="Neue Notizen"
                  />
                </LineChart>
              </ResponsiveContainer>
            </Box>
          </Paper>
        </Grid>

        {/* Top Tags */}
        <Grid size={{ xs: 12, md: 6 }}>
          <Paper sx={{ p: 3 }}>
            <Typography variant="h6" gutterBottom>
              Häufigste Themen
            </Typography>
            <Box sx={{ display: 'flex', flexWrap: 'wrap', gap: 1 }}>
              {data.topTags.map((tag, index) => (
                <Paper
                  key={tag}
                  sx={{
                    px: 2,
                    py: 1,
                    bgcolor: COLORS[index % COLORS.length],
                    color: 'white',
                    borderRadius: 2
                  }}
                >
                  <Typography variant="body2">{tag}</Typography>
                </Paper>
              ))}
              {data.topTags.length === 0 && (
                <Typography color="text.secondary">
                  Noch keine Tags gefunden
                </Typography>
              )}
            </Box>
          </Paper>
        </Grid>

        {/* Quick Stats */}
        <Grid size={{ xs: 12, md: 6 }}>
          <Paper sx={{ p: 3 }}>
            <Typography variant="h6" gutterBottom>
              Schnellübersicht
            </Typography>
            <Box sx={{ display: 'flex', flexDirection: 'column', gap: 2 }}>
              <Box sx={{ display: 'flex', justifyContent: 'space-between' }}>
                <Typography>Fächer:</Typography>
                <Typography fontWeight="bold">{data.notesByModule.length}</Typography>
              </Box>
              <Box sx={{ display: 'flex', justifyContent: 'space-between' }}>
                <Typography>Offene Aufgaben:</Typography>
                <Typography fontWeight="bold" color="warning.main">
                  {data.taskStats.pending}
                </Typography>
              </Box>
              <Box sx={{ display: 'flex', justifyContent: 'space-between' }}>
                <Typography>Erledigte Aufgaben:</Typography>
                <Typography fontWeight="bold" color="success.main">
                  {data.taskStats.completed}
                </Typography>
              </Box>
              <Box sx={{ display: 'flex', justifyContent: 'space-between' }}>
                <Typography>Durchschn. Notizen/Fach:</Typography>
                <Typography fontWeight="bold">
                  {data.notesByModule.length > 0
                    ? Math.round(data.totalNotes / data.notesByModule.length)
                    : 0}
                </Typography>
              </Box>
            </Box>
          </Paper>
        </Grid>
      </Grid>
    </Container>
  );
};

// Mock data for development
function getMockAnalytics(): AnalyticsData {
  return {
    notesByModule: [
      { module: 'Mathematik', count: 23 },
      { module: 'Physik', count: 15 },
      { module: 'Programmieren', count: 18 },
      { module: 'Chemie', count: 8 }
    ],
    taskStats: {
      completed: 12,
      pending: 5
    },
    notesOverTime: [
      { date: '01.01', count: 5 },
      { date: '02.01', count: 3 },
      { date: '03.01', count: 7 },
      { date: '04.01', count: 2 },
      { date: '05.01', count: 8 },
      { date: '06.01', count: 4 },
      { date: '07.01', count: 6 }
    ],
    topTags: ['Lineare Algebra', 'Komplexe Zahlen', 'Arrays', 'Mechanik', 'Thermodynamik'],
    totalNotes: 64,
    totalTasks: 17,
    totalEvents: 8
  };
}
