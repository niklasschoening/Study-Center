/**
 * BackendService
 *
 * HTTP client for communication with C++ backend server.
 * Handles all API requests to localhost:8765.
 */

import { Module, Task, Event, FileMetadata, FileTreeEntry, Vault, DashboardStats, Formula } from '@models';

interface HealthResponse {
  status: string;
}

interface PingResponse {
  message: string;
}

export interface SearchResult {
  type: 'note' | 'formula' | 'task' | 'event';
  title: string;
  category: string;
  snippet: string;
  path: string;
}

class BackendServiceClass {
  private readonly baseUrl = 'http://localhost:8765';

  /**
   * Generic request method with error handling
   */
  private async request<T>(
    endpoint: string,
    options?: RequestInit
  ): Promise<T> {
    try {
      const response = await fetch(`${this.baseUrl}${endpoint}`, {
        ...options,
        headers: {
          'Content-Type': 'application/json',
          ...options?.headers
        }
      });

      // For endpoints that return direct JSON (not wrapped in ApiResponse)
      const data = await response.json();

      if (!response.ok) {
        throw new Error(data.error || `HTTP ${response.status}`);
      }

      return data;
    } catch (err) {
      console.error(`API Error [${endpoint}]:`, err);
      throw err;
    }
  }

  /**
   * Health check endpoint
   */
  async health(): Promise<HealthResponse> {
    return this.request<HealthResponse>('/health');
  }

  /**
   * Ping endpoint - test connection
   */
  async ping(): Promise<PingResponse> {
    return this.request<PingResponse>('/api/ping');
  }

  /**
   * Check if backend is reachable
   */
  async isBackendReachable(): Promise<boolean> {
    try {
      const response = await this.health();
      return response.status === 'ok';
    } catch {
      return false;
    }
  }

  // ====== Dashboard & Module APIs ======

  /**
   * Get dashboard statistics and module overview
   */
  async getDashboardStats(): Promise<DashboardStats> {
    return this.request<DashboardStats>('/api/dashboard/stats');
  }

  /**
   * Get all modules/subjects
   */
  async getModules(): Promise<Module[]> {
    return this.request<Module[]>('/api/modules');
  }

  /**
   * Get detailed stats for a specific module
   */
  async getModuleStats(moduleName: string): Promise<Module> {
    return this.request<Module>(`/api/modules/${encodeURIComponent(moduleName)}/stats`);
  }

  /**
   * Get all notes for a specific module
   */
  async getModuleNotes(moduleName: string): Promise<FileMetadata[]> {
    return this.request<FileMetadata[]>(`/api/modules/${encodeURIComponent(moduleName)}/notes`);
  }

  /**
   * Get file tree for a specific module
   */
  async getModuleFileTree(moduleName: string): Promise<FileTreeEntry> {
    return this.request<FileTreeEntry>(`/api/modules/${encodeURIComponent(moduleName)}/files`);
  }

  /**
   * Get all formulas for a specific module
   */
  async getModuleFormulas(moduleName: string): Promise<Formula[]> {
    return this.request<Formula[]>(`/api/modules/${encodeURIComponent(moduleName)}/formulas`);
  }

  /**
   * Get list of existing formula collections in vault
   */
  async getFormulaCollections(): Promise<{ name: string; path: string }[]> {
    return this.request<{ name: string; path: string }[]>('/api/formula-collections');
  }

  /**
   * Create or update formula collection with selected formulas
   */
  async createFormulaCollection(
    name: string,
    formulaIds: string[],
    moduleName: string,
    appendTo?: string
  ): Promise<{ path: string }> {
    return this.request<{ path: string }>('/api/formula-collections/create', {
      method: 'POST',
      body: JSON.stringify({ name, formulaIds, module: moduleName, appendTo })
    });
  }

  // ====== Vault Management APIs ======

  /**
   * Scan a vault and get all markdown files
   */
  async scanVault(path: string): Promise<FileMetadata[]> {
    return this.request<FileMetadata[]>('/api/scan-vault', {
      method: 'POST',
      body: JSON.stringify({ path })
    });
  }

  /**
   * List all configured vaults
   */
  async listVaults(): Promise<Vault[]> {
    return this.request<Vault[]>('/api/vaults/list');
  }

  /**
   * Add a new vault
   */
  async addVault(name: string, path: string): Promise<Vault> {
    return this.request<Vault>('/api/vaults/add', {
      method: 'POST',
      body: JSON.stringify({ name, path })
    });
  }

  /**
   * Remove a vault
   */
  async removeVault(id: string): Promise<void> {
    return this.request<void>(`/api/vaults/remove/${id}`, {
      method: 'DELETE'
    });
  }

  // ====== Task Management APIs ======

  /**
   * Extract all tasks from vault
   */
  async getTasks(category?: string): Promise<Task[]> {
    const endpoint = category
      ? `/api/tasks?category=${encodeURIComponent(category)}`
      : '/api/tasks';
    return this.request<Task[]>(endpoint);
  }

  /**
   * Update task completion status
   */
  async updateTaskStatus(
    taskId: string,
    completed: boolean,
    sourceFile: string,
    lineNumber: number
  ): Promise<Task> {
    return this.request<Task>(`/api/tasks/${encodeURIComponent(taskId)}/status`, {
      method: 'PUT',
      body: JSON.stringify({ completed, sourceFile, lineNumber })
    });
  }

  /**
   * Delete a task
   */
  async deleteTask(taskId: string, sourceFile: string, lineNumber: number): Promise<void> {
    return this.request<void>(
      `/api/tasks/${encodeURIComponent(taskId)}?sourceFile=${encodeURIComponent(sourceFile)}&lineNumber=${lineNumber}`,
      { method: 'DELETE' }
    );
  }

  /**
   * Create a new task
   */
  async createTask(
    title: string,
    description: string,
    category: string,
    dueDate?: string
  ): Promise<Task> {
    return this.request<Task>('/api/tasks/create', {
      method: 'POST',
      body: JSON.stringify({ title, description, category, dueDate })
    });
  }

  // ====== Event Management APIs ======

  /**
   * Extract all events from vault
   */
  async getEvents(category?: string): Promise<Event[]> {
    const endpoint = category
      ? `/api/events?category=${encodeURIComponent(category)}`
      : '/api/events';
    return this.request<Event[]>(endpoint);
  }

  /**
   * Create a new event
   */
  async createEvent(
    title: string,
    category: string,
    startTime: string,
    durationMinutes: number
  ): Promise<Event> {
    return this.request<Event>('/api/events/create', {
      method: 'POST',
      body: JSON.stringify({ title, category, startTime, durationMinutes })
    });
  }

  /**
   * Delete an event
   */
  async deleteEvent(eventId: string, sourceFile: string, lineNumber: number): Promise<void> {
    return this.request<void>(
      `/api/events/${encodeURIComponent(eventId)}?sourceFile=${encodeURIComponent(sourceFile)}&lineNumber=${lineNumber}`,
      { method: 'DELETE' }
    );
  }

  // ====== Formula & Summary APIs ======

  /**
   * Generate formula collection for a subject
   */
  async generateFormulas(category: string): Promise<{ path: string }> {
    return this.request<{ path: string }>('/api/generate-formulas', {
      method: 'POST',
      body: JSON.stringify({ category })
    });
  }

  /**
   * Generate summary for a subject
   */
  async generateSummary(category: string): Promise<{ path: string }> {
    return this.request<{ path: string }>('/api/generate-summary', {
      method: 'POST',
      body: JSON.stringify({ category })
    });
  }

  /**
   * Open a file in Obsidian
   */
  async openInObsidian(filePath: string): Promise<void> {
    return this.request<void>('/api/open-in-obsidian', {
      method: 'POST',
      body: JSON.stringify({ filePath })
    });
  }

  // ====== Note Creation API ======

  /**
   * Create a new note
   */
  async createNote(
    module: string,
    title: string,
    template: string = 'standard'
  ): Promise<{ path: string; created: string }> {
    return this.request<{ path: string; created: string }>('/api/create-note', {
      method: 'POST',
      body: JSON.stringify({ module, title, template })
    });
  }

  // ====== Search API ======

  /**
   * Search across all content (notes, formulas, tasks, events)
   */
  async search(query: string): Promise<SearchResult[]> {
    return this.request<SearchResult[]>(`/api/search?q=${encodeURIComponent(query)}`);
  }

  // ====== Analytics API ======

  /**
   * Get analytics data for statistics dashboard
   */
  async getAnalytics(): Promise<AnalyticsData> {
    return this.request<AnalyticsData>('/api/analytics');
  }

  // ====== Google Auth API ======

  /**
   * Get Google authentication status
   */
  async getGoogleAuthStatus(): Promise<{ authenticated: boolean; hasToken: boolean }> {
    return this.request<{ authenticated: boolean; hasToken: boolean }>('/api/auth/google/status');
  }

  /**
   * Start Google OAuth flow via Electron IPC
   */
  async startGoogleAuth(clientId: string, clientSecret: string): Promise<{ success: boolean }> {
    // Use Electron IPC to trigger OAuth flow in main process
    const { ipcRenderer } = require('electron');
    return ipcRenderer.invoke('google:startAuth', clientId, clientSecret);
  }

  /**
   * Logout from Google
   */
  async googleLogout(): Promise<void> {
    await this.request<void>('/api/auth/google/logout', { method: 'POST' });
  }

  /**
   * Get sync status (number of synced items)
   */
  async getSyncStatus(): Promise<{ tasks: number; events: number }> {
    return this.request<{ tasks: number; events: number }>('/api/sync/status');
  }

  // ====== Export API ======

  /**
   * Export all notes of a module as combined markdown
   */
  async exportModule(moduleName: string): Promise<void> {
    const response = await fetch(`${this.baseUrl}/api/export/module?name=${encodeURIComponent(moduleName)}`);
    if (!response.ok) {
      throw new Error('Export failed');
    }
    const blob = await response.blob();
    const url = window.URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `${moduleName}_export.md`;
    document.body.appendChild(a);
    a.click();
    window.URL.revokeObjectURL(url);
    document.body.removeChild(a);
  }

  /**
   * Export formulas for a module as markdown
   */
  async exportFormulas(moduleName: string): Promise<void> {
    const response = await fetch(`${this.baseUrl}/api/export/formulas?module=${encodeURIComponent(moduleName)}`);
    if (!response.ok) {
      throw new Error('Export failed');
    }
    const blob = await response.blob();
    const url = window.URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `Formelsammlung_${moduleName}.md`;
    document.body.appendChild(a);
    a.click();
    window.URL.revokeObjectURL(url);
    document.body.removeChild(a);
  }

  /**
   * Create a backup of the vault
   */
  async createBackup(): Promise<{ path: string; size: number; created: string }> {
    return this.request<{ path: string; size: number; created: string }>('/api/backup', {
      method: 'POST'
    });
  }
}

export interface AnalyticsData {
  notesByModule: { module: string; count: number }[];
  taskStats: { completed: number; pending: number };
  notesOverTime: { date: string; count: number }[];
  topTags: string[];
  totalNotes: number;
  totalTasks: number;
  totalEvents: number;
}

// Export singleton instance
export const BackendService = new BackendServiceClass();
