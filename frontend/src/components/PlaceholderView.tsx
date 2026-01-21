import React from 'react';
import { Container, Typography, Paper } from '@mui/material';
import { Construction as ConstructionIcon } from '@mui/icons-material';

interface PlaceholderViewProps {
  title: string;
  description?: string;
}

export const PlaceholderView: React.FC<PlaceholderViewProps> = ({
  title,
  description = 'Diese Seite wird in einem zukünftigen Schritt implementiert.'
}) => {
  return (
    <Container maxWidth="md">
      <Paper sx={{ p: 6, textAlign: 'center', mt: 8 }}>
        <ConstructionIcon sx={{ fontSize: 80, color: 'text.secondary', mb: 2 }} />
        <Typography variant="h3" gutterBottom>
          {title}
        </Typography>
        <Typography variant="body1" color="text.secondary">
          {description}
        </Typography>
      </Paper>
    </Container>
  );
};
