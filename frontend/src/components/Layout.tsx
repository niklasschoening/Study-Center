import React from 'react';
import {
  AppBar,
  Toolbar,
  Typography,
  IconButton,
  Box,
  Drawer,
  List,
  ListItem,
  ListItemButton,
  ListItemIcon,
  ListItemText,
  Divider,
  Chip
} from '@mui/material';
import {
  Menu as MenuIcon,
  Dashboard as DashboardIcon,
  Folder as FolderIcon,
  Settings as SettingsIcon,
  Assessment as StatsIcon,
  Assignment as TaskIcon,
  Event as EventIcon
} from '@mui/icons-material';
import { useNavigate, useLocation } from 'react-router-dom';
import { SearchBar } from './SearchBar';

// Platform detection for shortcut display and title bar
const isMac = typeof window !== 'undefined' && navigator.platform.toUpperCase().indexOf('MAC') >= 0;
const modKey = isMac ? '⌘' : 'Ctrl+';


interface LayoutProps {
  children: React.ReactNode;
}

const DRAWER_WIDTH = 240;

export const Layout: React.FC<LayoutProps> = ({ children }) => {
  const navigate = useNavigate();
  const location = useLocation();
  const [mobileOpen, setMobileOpen] = React.useState(false);

  const handleDrawerToggle = () => {
    setMobileOpen(!mobileOpen);
  };

  const menuItems = [
    { text: 'Dashboard', icon: <DashboardIcon />, path: '/', shortcut: '1' },
    { text: 'Aufgaben', icon: <TaskIcon />, path: '/tasks', shortcut: '2' },
    { text: 'Termine', icon: <EventIcon />, path: '/events', shortcut: '3' },
    { text: 'Vaults', icon: <FolderIcon />, path: '/vaults', shortcut: '4' },
    { text: 'Statistiken', icon: <StatsIcon />, path: '/analytics', shortcut: '5' },
    { text: 'Einstellungen', icon: <SettingsIcon />, path: '/settings', shortcut: ',' }
  ];

  const drawer = (
    <Box>
      <Toolbar sx={{ WebkitAppRegion: 'drag', pl: isMac ? '78px' : undefined }}>
        <Typography variant="h6" noWrap component="div">
          Study-Center
        </Typography>
      </Toolbar>
      <Divider />
      <List>
        {menuItems.map((item) => (
          <ListItem key={item.text} disablePadding>
            <ListItemButton
              selected={location.pathname === item.path}
              onClick={() => {
                navigate(item.path);
                setMobileOpen(false);
              }}
            >
              <ListItemIcon>{item.icon}</ListItemIcon>
              <ListItemText primary={item.text} />
              <Chip
                label={`${modKey}${item.shortcut}`}
                size="small"
                variant="outlined"
                sx={{
                  height: 20,
                  fontSize: '0.65rem',
                  color: 'text.secondary',
                  borderColor: 'divider'
                }}
              />
            </ListItemButton>
          </ListItem>
        ))}
      </List>

      {/* Shortcuts Help */}
      <Divider sx={{ mt: 2 }} />
      <Box sx={{ p: 2 }}>
        <Typography variant="caption" color="text.secondary" display="block" gutterBottom>
          Tastenkürzel
        </Typography>
        <Typography variant="caption" color="text.secondary" display="block">
          {modKey}N - Neue Notiz
        </Typography>
        <Typography variant="caption" color="text.secondary" display="block">
          {modKey}F - Suche
        </Typography>
      </Box>
    </Box>
  );

  return (
    <Box sx={{ display: 'flex' }}>
      {/* App Bar */}
      <AppBar
        position="fixed"
        sx={{
          width: { sm: `calc(100% - ${DRAWER_WIDTH}px)` },
          ml: { sm: `${DRAWER_WIDTH}px` },
          WebkitAppRegion: 'drag'
        }}
      >
        <Toolbar>
          <IconButton
            color="inherit"
            edge="start"
            onClick={handleDrawerToggle}
            sx={{ mr: 2, display: { sm: 'none' }, WebkitAppRegion: 'no-drag' }}
          >
            <MenuIcon />
          </IconButton>
          <Typography variant="h6" noWrap component="div" sx={{ flexGrow: 0, mr: 3 }}>
            Study-Center
          </Typography>
          <Box sx={{ flexGrow: 1, display: 'flex', justifyContent: 'center', WebkitAppRegion: 'no-drag' }}>
            <SearchBar />
          </Box>
        </Toolbar>
      </AppBar>

      {/* Drawer */}
      <Box
        component="nav"
        sx={{ width: { sm: DRAWER_WIDTH }, flexShrink: { sm: 0 } }}
      >
        {/* Mobile drawer */}
        <Drawer
          variant="temporary"
          open={mobileOpen}
          onClose={handleDrawerToggle}
          ModalProps={{ keepMounted: true }}
          sx={{
            display: { xs: 'block', sm: 'none' },
            '& .MuiDrawer-paper': { boxSizing: 'border-box', width: DRAWER_WIDTH }
          }}
        >
          {drawer}
        </Drawer>
        {/* Desktop drawer */}
        <Drawer
          variant="permanent"
          sx={{
            display: { xs: 'none', sm: 'block' },
            '& .MuiDrawer-paper': { boxSizing: 'border-box', width: DRAWER_WIDTH }
          }}
          open
        >
          {drawer}
        </Drawer>
      </Box>

      {/* Main Content */}
      <Box
        component="main"
        sx={{
          flexGrow: 1,
          p: 3,
          width: { sm: `calc(100% - ${DRAWER_WIDTH}px)` },
          mt: 8
        }}
      >
        {children}
      </Box>
    </Box>
  );
};
