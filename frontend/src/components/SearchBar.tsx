import React, { useState, useEffect, useRef } from 'react';
import {
  Box,
  TextField,
  InputAdornment,
  Paper,
  List,
  ListItemButton,
  ListItemIcon,
  ListItemText,
  Typography,
  Chip,
  CircularProgress,
  ClickAwayListener
} from '@mui/material';
import {
  Search as SearchIcon,
  Description as NoteIcon,
  Functions as FormulaIcon,
  CheckBox as TaskIcon,
  Event as EventIcon
} from '@mui/icons-material';
import { useNavigate } from 'react-router-dom';
import { BackendService, SearchResult } from '@services/BackendService';

export const SearchBar: React.FC = () => {
  const navigate = useNavigate();
  const [query, setQuery] = useState('');
  const [results, setResults] = useState<SearchResult[]>([]);
  const [loading, setLoading] = useState(false);
  const [showResults, setShowResults] = useState(false);
  const inputRef = useRef<HTMLInputElement>(null);

  // Keyboard shortcut: Cmd+F or Ctrl+F
  useEffect(() => {
    const handleKeyDown = (e: KeyboardEvent) => {
      if ((e.metaKey || e.ctrlKey) && e.key === 'f') {
        e.preventDefault();
        inputRef.current?.focus();
      }
      if (e.key === 'Escape') {
        setShowResults(false);
        inputRef.current?.blur();
      }
    };

    window.addEventListener('keydown', handleKeyDown);
    return () => window.removeEventListener('keydown', handleKeyDown);
  }, []);

  // Debounced search
  useEffect(() => {
    if (!query.trim()) {
      setResults([]);
      setShowResults(false);
      return;
    }

    const timeoutId = setTimeout(async () => {
      setLoading(true);
      try {
        const data = await BackendService.search(query);
        setResults(data);
        setShowResults(true);
      } catch (err) {
        console.error('Search failed:', err);
        // Show mock results for development
        setResults(getMockResults(query));
        setShowResults(true);
      } finally {
        setLoading(false);
      }
    }, 300);

    return () => clearTimeout(timeoutId);
  }, [query]);

  const handleResultClick = (result: SearchResult) => {
    setShowResults(false);
    setQuery('');

    if (result.type === 'note' || result.type === 'formula') {
      // Navigate to module detail
      navigate(`/module/${encodeURIComponent(result.category)}`);
    } else {
      // Navigate to module detail with specific tab
      navigate(`/module/${encodeURIComponent(result.category)}`);
    }
  };

  const getIcon = (type: string) => {
    switch (type) {
      case 'formula': return <FormulaIcon color="secondary" />;
      case 'task': return <TaskIcon color="warning" />;
      case 'event': return <EventIcon color="info" />;
      default: return <NoteIcon color="primary" />;
    }
  };

  const getTypeLabel = (type: string) => {
    switch (type) {
      case 'formula': return 'Formel';
      case 'task': return 'Aufgabe';
      case 'event': return 'Termin';
      default: return 'Notiz';
    }
  };

  return (
    <ClickAwayListener onClickAway={() => setShowResults(false)}>
      <Box sx={{ position: 'relative', width: '100%', maxWidth: 400 }}>
        <TextField
          inputRef={inputRef}
          size="small"
          placeholder="Suche... (Cmd+F)"
          value={query}
          onChange={(e) => setQuery(e.target.value)}
          onFocus={() => query && setShowResults(true)}
          fullWidth
          InputProps={{
            startAdornment: (
              <InputAdornment position="start">
                {loading ? <CircularProgress size={20} /> : <SearchIcon />}
              </InputAdornment>
            ),
            sx: {
              bgcolor: 'rgba(255,255,255,0.15)',
              '&:hover': { bgcolor: 'rgba(255,255,255,0.25)' },
              '& input': { color: 'white' },
              '& input::placeholder': { color: 'rgba(255,255,255,0.7)' }
            }
          }}
        />

        {/* Search Results Dropdown */}
        {showResults && results.length > 0 && (
          <Paper
            sx={{
              position: 'absolute',
              top: '100%',
              left: 0,
              right: 0,
              mt: 1,
              maxHeight: 400,
              overflow: 'auto',
              zIndex: 1000
            }}
            elevation={8}
          >
            <List dense>
              {results.map((result, index) => (
                <ListItemButton
                  key={index}
                  onClick={() => handleResultClick(result)}
                >
                  <ListItemIcon sx={{ minWidth: 40 }}>
                    {getIcon(result.type)}
                  </ListItemIcon>
                  <ListItemText
                    primary={
                      <Box display="flex" alignItems="center" gap={1}>
                        <Typography variant="body2" fontWeight="medium">
                          {result.title}
                        </Typography>
                        <Chip
                          label={getTypeLabel(result.type)}
                          size="small"
                          variant="outlined"
                          sx={{ height: 20, fontSize: '0.7rem' }}
                        />
                      </Box>
                    }
                    secondary={
                      <>
                        <Typography component="span" variant="caption" color="text.secondary">
                          {result.category}
                        </Typography>
                        {result.snippet && (
                          <Typography
                            component="span"
                            variant="caption"
                            color="text.secondary"
                            sx={{ display: 'block', mt: 0.5 }}
                          >
                            ...{result.snippet}...
                          </Typography>
                        )}
                      </>
                    }
                  />
                </ListItemButton>
              ))}
            </List>
          </Paper>
        )}

        {/* No Results */}
        {showResults && query && results.length === 0 && !loading && (
          <Paper
            sx={{
              position: 'absolute',
              top: '100%',
              left: 0,
              right: 0,
              mt: 1,
              p: 2,
              zIndex: 1000
            }}
            elevation={8}
          >
            <Typography variant="body2" color="text.secondary" textAlign="center">
              Keine Ergebnisse für "{query}"
            </Typography>
          </Paper>
        )}
      </Box>
    </ClickAwayListener>
  );
};

// Mock results for development
function getMockResults(query: string): SearchResult[] {
  const q = query.toLowerCase();
  const allResults: SearchResult[] = [
    { type: 'note', title: 'Komplexe Zahlen', category: 'Mathematik', snippet: 'Einführung in komplexe Zahlen und deren Darstellung', path: 'Mathe/Komplexe_Zahlen.md' },
    { type: 'formula', title: 'Euler-Formel', category: 'Mathematik', snippet: 'e^(iπ) + 1 = 0', path: 'Mathe/Formeln.md' },
    { type: 'task', title: 'Übungsblatt 5 lösen', category: 'Mathematik', snippet: 'Aufgaben zu Integralen', path: 'Mathe/Aufgaben.md' },
    { type: 'event', title: 'Klausur Analysis', category: 'Mathematik', snippet: '20.01.2025 10:00', path: 'Mathe/Termine.md' },
    { type: 'note', title: 'Mechanik Grundlagen', category: 'Physik', snippet: 'Newton\'sche Axiome', path: 'Physik/Mechanik.md' },
    { type: 'note', title: 'Datenstrukturen', category: 'Programmieren', snippet: 'Arrays, Listen, Bäume', path: 'Prog/Datenstrukturen.md' }
  ];

  return allResults.filter(r =>
    r.title.toLowerCase().includes(q) ||
    r.category.toLowerCase().includes(q) ||
    r.snippet.toLowerCase().includes(q)
  ).slice(0, 5);
}
