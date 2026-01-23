import { createTheme, Theme } from '@mui/material';

/**
 * Zentrale Farbdefinitionen - hier ändern, um das gesamte Design anzupassen.
 */
export const colors = {
  // Akzentfarben (gleich für beide Modi)
  primary: {
    main: '#5b8def',
    light: '#8bb4ff',
    dark: '#3a6bc9',
  },
  secondary: {
    main: '#a855f7',
    light: '#c084fc',
    dark: '#7c3aed',
  },

  // Chart-/Diagrammfarben
  chart: ['#5b8def', '#a855f7', '#8bb4ff', '#c084fc', '#7c3aed', '#3a6bc9'],

  // Dark Mode spezifisch
  dark: {
    background: {
      default: '#1a1a2e',
      paper: '#242442',
      sidebar: '#1e1e38',
      appBar: '#16162a',
    },
    text: {
      primary: '#ffffff',
      secondary: '#b0b0c8',
    },
    warning: {
      main: '#38bdf8',
      light: '#1e3a5f',
      dark: '#0284c7',
    },
    success: {
      main: '#6ee7b7',
      light: '#1a3a2e',
      dark: '#059669',
    },
    info: {
      main: '#818cf8',
      light: '#2a2a5a',
      dark: '#4f46e5',
    },
    error: {
      main: '#f472b6',
      light: '#3a1a2e',
      dark: '#db2777',
    },
    divider: 'rgba(255, 255, 255, 0.12)',
    borderLight: 'rgba(255, 255, 255, 0.08)',
  },

  // Light Mode spezifisch
  light: {
    background: {
      default: '#f5f5fa',
      paper: '#ffffff',
      sidebar: '#f0f0f8',
      appBar: '#ffffff',
    },
    text: {
      primary: '#1a1a2e',
      secondary: '#5a5a7a',
    },
    warning: {
      main: '#0284c7',
      light: '#e0f2fe',
      dark: '#075985',
    },
    success: {
      main: '#059669',
      light: '#d1fae5',
      dark: '#065f46',
    },
    info: {
      main: '#4f46e5',
      light: '#e0e7ff',
      dark: '#3730a3',
    },
    error: {
      main: '#db2777',
      light: '#fce7f3',
      dark: '#9d174d',
    },
    divider: 'rgba(0, 0, 0, 0.12)',
    borderLight: 'rgba(0, 0, 0, 0.06)',
  },
};

export type ThemeMode = 'dark' | 'light';

export function createAppTheme(mode: ThemeMode): Theme {
  const modeColors = mode === 'dark' ? colors.dark : colors.light;

  return createTheme({
    palette: {
      mode,
      primary: colors.primary,
      secondary: colors.secondary,
      background: {
        default: modeColors.background.default,
        paper: modeColors.background.paper,
      },
      warning: modeColors.warning,
      success: modeColors.success,
      info: modeColors.info,
      error: modeColors.error,
      text: modeColors.text,
      divider: modeColors.divider,
    },
    typography: {
      fontFamily: '-apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif',
    },
    components: {
      MuiAppBar: {
        styleOverrides: {
          root: {
            backgroundColor: modeColors.background.appBar,
            ...(mode === 'light' && {
              borderBottom: `1px solid ${modeColors.borderLight}`,
              boxShadow: 'none',
            }),
          },
        },
      },
      MuiDrawer: {
        styleOverrides: {
          paper: {
            backgroundColor: modeColors.background.sidebar,
            borderRight: `1px solid ${modeColors.borderLight}`,
          },
        },
      },
      MuiPaper: {
        styleOverrides: {
          root: {
            backgroundImage: 'none',
          },
        },
      },
    },
  });
}

// Default theme (für Rückwärtskompatibilität)
export const theme = createAppTheme('dark');
