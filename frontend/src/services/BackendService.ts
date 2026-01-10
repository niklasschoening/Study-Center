/**
 * BackendService
 *
 * HTTP client for communication with C++ backend server.
 * Handles all API requests to localhost:8765.
 */

interface HealthResponse {
  status: string;
}

interface PingResponse {
  message: string;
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
}

// Export singleton instance
export const BackendService = new BackendServiceClass();
