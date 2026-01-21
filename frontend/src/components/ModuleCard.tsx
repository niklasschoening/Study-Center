import React from 'react';
import {
  Card,
  CardContent,
  CardActions,
  Typography,
  Button,
  Box,
  Chip,
  Stack
} from '@mui/material';
import {
  School as SchoolIcon,
  Assignment as AssignmentIcon,
  Event as EventIcon,
  MenuBook as FormulaIcon
} from '@mui/icons-material';
import { Module } from '@models';

interface ModuleCardProps {
  module: Module;
  onClick: () => void;
  onOpenFormulas: () => void;
}

export const ModuleCard: React.FC<ModuleCardProps> = ({
  module,
  onClick,
  onOpenFormulas
}) => {
  const formatDate = (dateStr?: string): string => {
    if (!dateStr) return 'Kein Termin';
    const date = new Date(dateStr);
    return date.toLocaleDateString('de-DE', {
      day: '2-digit',
      month: '2-digit',
      year: 'numeric'
    });
  };

  return (
    <Card
      sx={{
        height: '100%',
        display: 'flex',
        flexDirection: 'column',
        transition: 'all 0.2s ease-in-out',
        '&:hover': {
          transform: 'translateY(-4px)',
          boxShadow: 6,
          cursor: 'pointer'
        }
      }}
      onClick={onClick}
    >
      <CardContent sx={{ flexGrow: 1 }}>
        {/* Module Title */}
        <Box display="flex" alignItems="center" mb={2}>
          <SchoolIcon sx={{ mr: 1, color: module.color || 'primary.main' }} />
          <Typography variant="h5" component="h2">
            {module.name}
          </Typography>
        </Box>

        {/* Stats */}
        <Stack spacing={1.5}>
          <Box display="flex" alignItems="center">
            <AssignmentIcon sx={{ mr: 1, fontSize: 20, color: 'text.secondary' }} />
            <Typography variant="body2" color="text.secondary">
              {module.noteCount} Notizen
            </Typography>
          </Box>

          <Box display="flex" alignItems="center">
            <AssignmentIcon sx={{ mr: 1, fontSize: 20, color: 'warning.main' }} />
            <Typography variant="body2">
              {module.openTaskCount} offene Aufgaben
            </Typography>
          </Box>

          <Box display="flex" alignItems="center">
            <EventIcon sx={{ mr: 1, fontSize: 20, color: 'info.main' }} />
            <Typography variant="body2">
              Nächster Termin: {module.nextEvent ? formatDate(module.nextEvent.startTime) : 'Kein Termin'}
            </Typography>
          </Box>
        </Stack>

        {/* Last Updated */}
        {module.lastUpdated && (
          <Box mt={2}>
            <Chip
              label={`Aktualisiert: ${new Date(module.lastUpdated).toLocaleDateString('de-DE')}`}
              size="small"
              variant="outlined"
            />
          </Box>
        )}
      </CardContent>

      <CardActions sx={{ justifyContent: 'space-between', px: 2, pb: 2 }}>
        <Button
          size="small"
          startIcon={<FormulaIcon />}
          onClick={(e) => {
            e.stopPropagation();
            onOpenFormulas();
          }}
        >
          Formelsammlung
        </Button>
        <Button size="small" variant="contained">
          Details
        </Button>
      </CardActions>
    </Card>
  );
};
