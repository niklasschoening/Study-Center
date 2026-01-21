// Core Models for Study-Center Frontend

export interface Module {
  name: string;
  noteCount: number;
  openTaskCount: number;
  nextEvent?: Event;
  lastUpdated?: string;
  color?: string; // Optional: for visual distinction
}

export interface Task {
  id: string;
  title: string;
  description: string;
  category: string; // Fach/Module name
  dueDate?: string; // ISO format
  completed: boolean;
  sourceFile: string;
  lineNumber?: number;
}

export interface Event {
  id: string;
  title: string;
  category: string; // Fach/Module name
  startTime: string; // ISO 8601
  durationMinutes: number;
  sourceFile: string;
  lineNumber?: number;
}

export interface FileMetadata {
  path: string;
  filename: string;
  size: number;
  modified_date: string;
  module: string;
}

export interface FileTreeEntry {
  name: string;
  path: string;
  type: 'file' | 'folder';
  extension: string;
  size: number;
  modified: string;
  children?: FileTreeEntry[];
  isSystemFile: boolean;
}

export interface ContentBlock {
  type: 'FORMULA' | 'TASK' | 'EVENT' | 'SUMMARY';
  category: string;
  content: string;
  sourceFile: string;
  lineNumber: number;
}

export interface Formula {
  id: string;
  content: string;
  category: string;
  sourceFile: string;
  lineNumber: number;
}

export interface Vault {
  id: string;
  name: string;
  path: string;
  created: string;
}

export interface DashboardStats {
  modules: Module[];
  totalNotes: number;
  totalTasks: number;
  completedTasks: number;
  upcomingEvents: number;
}
