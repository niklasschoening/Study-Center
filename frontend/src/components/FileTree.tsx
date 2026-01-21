import React, { useState } from 'react';
import {
  Box,
  List,
  ListItem,
  ListItemButton,
  ListItemIcon,
  ListItemText,
  Collapse,
  Typography,
  IconButton,
  Tooltip
} from '@mui/material';
import {
  Folder as FolderIcon,
  FolderOpen as FolderOpenIcon,
  Description as FileIcon,
  PictureAsPdf as PdfIcon,
  Image as ImageIcon,
  InsertDriveFile as GenericFileIcon,
  ExpandMore as ExpandMoreIcon,
  ChevronRight as ChevronRightIcon,
  OpenInNew as OpenExternalIcon
} from '@mui/icons-material';
import { FileTreeEntry } from '@models';

interface FileTreeProps {
  tree: FileTreeEntry;
  onFileClick: (file: FileTreeEntry) => void;
  hideSystemFiles?: boolean;
}

const getFileIcon = (extension: string) => {
  switch (extension.toLowerCase()) {
    case '.md':
      return <FileIcon color="primary" />;
    case '.pdf':
      return <PdfIcon color="error" />;
    case '.png':
    case '.jpg':
    case '.jpeg':
    case '.gif':
    case '.webp':
      return <ImageIcon color="success" />;
    default:
      return <GenericFileIcon />;
  }
};

const formatFileSize = (bytes: number): string => {
  if (bytes < 1024) return `${bytes} B`;
  if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
  return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
};

interface FileTreeItemProps {
  entry: FileTreeEntry;
  depth: number;
  onFileClick: (file: FileTreeEntry) => void;
  hideSystemFiles: boolean;
}

const FileTreeItem: React.FC<FileTreeItemProps> = ({
  entry,
  depth,
  onFileClick,
  hideSystemFiles
}) => {
  const [isOpen, setIsOpen] = useState(depth === 0);

  // Hide system files if requested
  if (hideSystemFiles && entry.isSystemFile) {
    return null;
  }

  const isFolder = entry.type === 'folder';
  const hasChildren = isFolder && entry.children && entry.children.length > 0;

  // Filter children to exclude system files if needed
  const visibleChildren = hideSystemFiles
    ? entry.children?.filter(child => !child.isSystemFile)
    : entry.children;

  const handleClick = () => {
    if (isFolder) {
      setIsOpen(!isOpen);
    } else {
      onFileClick(entry);
    }
  };

  const handleOpenExternal = (e: React.MouseEvent) => {
    e.stopPropagation();
    // Open non-markdown files in default app
    if (entry.extension !== '.md') {
      onFileClick(entry);
    }
  };

  return (
    <>
      <ListItem
        disablePadding
        sx={{ display: 'block' }}
      >
        <ListItemButton
          onClick={handleClick}
          sx={{
            pl: 2 + depth * 2,
            py: 0.5
          }}
        >
          {isFolder && (
            <ListItemIcon sx={{ minWidth: 24 }}>
              {isOpen ? <ExpandMoreIcon fontSize="small" /> : <ChevronRightIcon fontSize="small" />}
            </ListItemIcon>
          )}
          {!isFolder && (
            <ListItemIcon sx={{ minWidth: 24, ml: 3 }}>
              {/* Placeholder for alignment */}
            </ListItemIcon>
          )}
          <ListItemIcon sx={{ minWidth: 32 }}>
            {isFolder ? (
              isOpen ? <FolderOpenIcon color="warning" /> : <FolderIcon color="warning" />
            ) : (
              getFileIcon(entry.extension)
            )}
          </ListItemIcon>
          <ListItemText
            primary={entry.name}
            secondary={!isFolder ? formatFileSize(entry.size) : undefined}
            primaryTypographyProps={{
              variant: 'body2',
              sx: {
                fontWeight: isFolder ? 500 : 400,
                overflow: 'hidden',
                textOverflow: 'ellipsis',
                whiteSpace: 'nowrap'
              }
            }}
            secondaryTypographyProps={{
              variant: 'caption'
            }}
          />
          {!isFolder && entry.extension !== '.md' && (
            <Tooltip title="In Standard-App öffnen">
              <IconButton
                size="small"
                onClick={handleOpenExternal}
                sx={{ ml: 1 }}
              >
                <OpenExternalIcon fontSize="small" />
              </IconButton>
            </Tooltip>
          )}
        </ListItemButton>
      </ListItem>

      {isFolder && hasChildren && (
        <Collapse in={isOpen} timeout="auto" unmountOnExit>
          <List component="div" disablePadding>
            {visibleChildren?.map((child, index) => (
              <FileTreeItem
                key={`${child.path}-${index}`}
                entry={child}
                depth={depth + 1}
                onFileClick={onFileClick}
                hideSystemFiles={hideSystemFiles}
              />
            ))}
          </List>
        </Collapse>
      )}
    </>
  );
};

export const FileTree: React.FC<FileTreeProps> = ({
  tree,
  onFileClick,
  hideSystemFiles = true
}) => {
  // Filter root children
  const visibleChildren = hideSystemFiles
    ? tree.children?.filter(child => !child.isSystemFile)
    : tree.children;

  if (!visibleChildren || visibleChildren.length === 0) {
    return (
      <Box sx={{ p: 2, textAlign: 'center' }}>
        <Typography variant="body2" color="text.secondary">
          Keine Dateien gefunden
        </Typography>
      </Box>
    );
  }

  return (
    <List dense sx={{ width: '100%' }}>
      {visibleChildren.map((child, index) => (
        <FileTreeItem
          key={`${child.path}-${index}`}
          entry={child}
          depth={0}
          onFileClick={onFileClick}
          hideSystemFiles={hideSystemFiles}
        />
      ))}
    </List>
  );
};
