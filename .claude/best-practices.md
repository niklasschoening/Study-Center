# Study-Center - Best Practices & Coding Guidelines

## 📋 Inhaltsverzeichnis

1. [C++ Backend Best Practices](#cpp-backend)
2. [TypeScript/React Frontend Best Practices](#frontend)
3. [Cross-Platform Development](#cross-platform)
4. [Git Workflow](#git-workflow)
5. [Documentation Standards](#documentation)
6. [Error Handling](#error-handling)
7. [Performance Guidelines](#performance)
8. [Security Best Practices](#security)
9. [Testing Standards](#testing)

---

## 🔷 C++ Backend Best Practices {#cpp-backend}

### Code Organization

#### Header Files (.h)
```cpp
// include/file_scanner.h
#pragma once  // Modern alternative to header guards

#include <filesystem>
#include <vector>
#include <string>

namespace studycenter {

// Forward declarations wenn möglich
class MarkdownParser;

/**
 * @brief Scans Obsidian vault directories for markdown files
 * 
 * Recursively traverses vault structure and extracts metadata
 * from all .md files found.
 */
class FileScanner {
public:
    FileScanner() = default;
    ~FileScanner() = default;
    
    // Delete copy constructor/assignment (use Rule of Five or Zero)
    FileScanner(const FileScanner&) = delete;
    FileScanner& operator=(const FileScanner&) = delete;
    
    // Move semantics
    FileScanner(FileScanner&&) = default;
    FileScanner& operator=(FileScanner&&) = default;
    
    /**
     * @brief Scan vault directory for markdown files
     * @param vaultPath Absolute path to vault root
     * @return Vector of file metadata for all .md files
     * @throws std::filesystem::filesystem_error if path invalid
     */
    std::vector<FileMetadata> scanVault(
        const std::filesystem::path& vaultPath
    );
    
private:
    bool isMarkdownFile(const std::filesystem::path& path) const;
    std::string extractModule(const std::filesystem::path& path) const;
    
    // Member variables with trailing underscore
    size_t maxDepth_ = 10;
    bool followSymlinks_ = false;
};

} // namespace studycenter
```

#### Implementation Files (.cpp)
```cpp
// src/file_scanner.cpp
#include "file_scanner.h"
#include <algorithm>
#include <iostream>

namespace studycenter {

std::vector<FileMetadata> FileScanner::scanVault(
    const std::filesystem::path& vaultPath
) {
    // Early return on invalid input
    if (!std::filesystem::exists(vaultPath)) {
        throw std::filesystem::filesystem_error(
            "Vault path does not exist",
            vaultPath,
            std::make_error_code(std::errc::no_such_file_or_directory)
        );
    }
    
    std::vector<FileMetadata> files;
    files.reserve(100);  // Reserve expected size
    
    // Use range-based for with filesystem::recursive_directory_iterator
    for (const auto& entry : std::filesystem::recursive_directory_iterator(vaultPath)) {
        if (isMarkdownFile(entry.path())) {
            FileMetadata meta;
            meta.path = entry.path();
            meta.filename = entry.path().filename().string();
            meta.size = entry.file_size();
            meta.module = extractModule(entry.path());
            
            files.push_back(std::move(meta));
        }
    }
    
    return files;
}

bool FileScanner::isMarkdownFile(const std::filesystem::path& path) const {
    return path.extension() == ".md";
}

std::string FileScanner::extractModule(const std::filesystem::path& path) const {
    // Extract second-to-last path component as module
    // e.g., /vault/Mathe/Subdir/file.md -> "Mathe"
    auto components = path.parent_path();
    if (components.begin() != components.end()) {
        auto it = components.begin();
        ++it;  // Skip vault root
        if (it != components.end()) {
            return it->string();
        }
    }
    return "Unknown";
}

} // namespace studycenter
```

### Modern C++ Features

#### Use RAII (Resource Acquisition Is Initialization)
```cpp
// ✅ GOOD: File handle auto-closes
{
    std::ifstream file(path);
    if (file.is_open()) {
        // Use file
    }
}  // file auto-closes here

// ❌ BAD: Manual file handling
FILE* file = fopen(path.c_str(), "r");
// ... use file
fclose(file);  // Easy to forget!
```

#### Smart Pointers
```cpp
// ✅ GOOD: Use unique_ptr for ownership
auto parser = std::make_unique<MarkdownParser>();

// ✅ GOOD: Use shared_ptr for shared ownership
std::shared_ptr<Config> config = std::make_shared<Config>();

// ❌ BAD: Raw pointers
MarkdownParser* parser = new MarkdownParser();
// ... easy to leak memory
delete parser;
```

#### Range-based for loops
```cpp
// ✅ GOOD
for (const auto& file : files) {
    processFile(file);
}

// ✅ GOOD: Auto with structured bindings (C++17)
std::map<std::string, int> counts;
for (const auto& [key, value] : counts) {
    std::cout << key << ": " << value << std::endl;
}

// ❌ BAD
for (size_t i = 0; i < files.size(); ++i) {
    processFile(files[i]);
}
```

#### Use std::optional for nullable values
```cpp
// ✅ GOOD
std::optional<std::string> findModule(const std::filesystem::path& path) {
    if (/* found */) {
        return moduleName;
    }
    return std::nullopt;
}

// Usage
if (auto module = findModule(path)) {
    std::cout << "Found: " << *module << std::endl;
}

// ❌ BAD: Empty string as "null"
std::string findModule(const std::filesystem::path& path) {
    return "";  // Ambiguous!
}
```

### Error Handling

#### Use exceptions for exceptional cases
```cpp
// ✅ GOOD
void parseFile(const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) {
        throw std::runtime_error("File not found: " + path.string());
    }
    
    std::ifstream file(path);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file: " + path.string());
    }
    
    // Parse...
}

// Usage with try-catch
try {
    parseFile(path);
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
}
```

#### Logging instead of silent failures
```cpp
// ✅ GOOD: Log errors
if (!processFile(path)) {
    spdlog::error("Failed to process file: {}", path.string());
    return false;
}

// ❌ BAD: Silent failure
if (!processFile(path)) {
    return false;  // Why did it fail?
}
```

### Performance

#### Pass by const reference
```cpp
// ✅ GOOD: Avoid copies
void processMetadata(const FileMetadata& meta);

// ❌ BAD: Unnecessary copy
void processMetadata(FileMetadata meta);
```

#### Use move semantics
```cpp
// ✅ GOOD
std::vector<FileMetadata> createMetadata() {
    std::vector<FileMetadata> files;
    // ... fill files
    return files;  // RVO (Return Value Optimization) or move
}

// ✅ GOOD: Explicit move
FileMetadata meta = createMetadata();
processMetadata(std::move(meta));  // meta is now empty
```

#### Reserve vector capacity
```cpp
// ✅ GOOD
std::vector<FileMetadata> files;
files.reserve(expectedSize);
for (...) {
    files.push_back(meta);
}

// ❌ BAD: Multiple reallocations
std::vector<FileMetadata> files;
for (...) {
    files.push_back(meta);  // May reallocate many times
}
```

---

## 🔷 TypeScript/React Frontend Best Practices {#frontend}

### Component Structure

#### Functional Components with Hooks
```typescript
// src/components/ModuleCard.tsx
import React from 'react';
import { Module } from '../models/Module';

interface ModuleCardProps {
  module: Module;
  onClick?: () => void;
}

/**
 * Card component displaying module overview
 * Shows note count, task count, and next event
 */
export const ModuleCard: React.FC<ModuleCardProps> = ({ 
  module, 
  onClick 
}) => {
  return (
    <div 
      className="bg-white rounded-lg shadow-md p-6 cursor-pointer hover:shadow-lg transition-shadow"
      onClick={onClick}
    >
      <h2 className="text-2xl font-bold mb-2">{module.name}</h2>
      
      <div className="text-gray-600 space-y-1">
        <p>{module.noteCount} Notizen</p>
        <p>{module.openTaskCount} offene Aufgaben</p>
        {module.nextEvent && (
          <p>Nächster Termin: {formatDate(module.nextEvent.startTime)}</p>
        )}
      </div>
    </div>
  );
};

// Helper function outside component
function formatDate(isoString: string): string {
  return new Date(isoString).toLocaleDateString('de-DE');
}
```

#### Custom Hooks
```typescript
// src/hooks/useBackend.ts
import { useState, useEffect } from 'react';
import { BackendService } from '../services/BackendService';

export function useModules(vaultId: string) {
  const [modules, setModules] = useState<Module[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<Error | null>(null);
  
  useEffect(() => {
    let isMounted = true;
    
    const loadModules = async () => {
      try {
        setLoading(true);
        const data = await BackendService.getModules(vaultId);
        
        if (isMounted) {
          setModules(data);
          setError(null);
        }
      } catch (err) {
        if (isMounted) {
          setError(err as Error);
        }
      } finally {
        if (isMounted) {
          setLoading(false);
        }
      }
    };
    
    loadModules();
    
    return () => {
      isMounted = false;  // Cleanup to prevent state updates after unmount
    };
  }, [vaultId]);
  
  return { modules, loading, error };
}

// Usage in component
const Dashboard: React.FC = () => {
  const { modules, loading, error } = useModules(currentVaultId);
  
  if (loading) return <Spinner />;
  if (error) return <ErrorMessage error={error} />;
  
  return <ModuleGrid modules={modules} />;
};
```

### Service Layer Pattern

```typescript
// src/services/BackendService.ts
interface ApiResponse<T> {
  data?: T;
  error?: string;
}

class BackendServiceClass {
  private readonly baseUrl = 'http://localhost:8765/api';
  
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
      
      const data: ApiResponse<T> = await response.json();
      
      if (!response.ok || data.error) {
        throw new Error(data.error || `HTTP ${response.status}`);
      }
      
      return data.data!;
    } catch (err) {
      console.error(`API Error [${endpoint}]:`, err);
      throw err;
    }
  }
  
  // Public API methods
  async scanVault(path: string): Promise<FileMetadata[]> {
    return this.request<FileMetadata[]>('/scan-vault', {
      method: 'POST',
      body: JSON.stringify({ path })
    });
  }
  
  async getModules(vaultId: string): Promise<Module[]> {
    return this.request<Module[]>(`/vaults/${vaultId}/modules`);
  }
  
  async createNote(
    vaultId: string, 
    module: string, 
    title: string
  ): Promise<{ path: string }> {
    return this.request('/create-note', {
      method: 'POST',
      body: JSON.stringify({ vaultId, module, title })
    });
  }
}

// Export singleton instance
export const BackendService = new BackendServiceClass();
```

### State Management

#### Context for Global State
```typescript
// src/contexts/VaultContext.tsx
import React, { createContext, useContext, useState, useEffect } from 'react';

interface VaultContextType {
  currentVaultId: string | null;
  setCurrentVaultId: (id: string) => void;
  vaults: Vault[];
  loadVaults: () => Promise<void>;
}

const VaultContext = createContext<VaultContextType | undefined>(undefined);

export const VaultProvider: React.FC<{ children: React.ReactNode }> = ({ children }) => {
  const [currentVaultId, setCurrentVaultId] = useState<string | null>(null);
  const [vaults, setVaults] = useState<Vault[]>([]);
  
  const loadVaults = async () => {
    const data = await BackendService.listVaults();
    setVaults(data);
    
    // Auto-select first vault if none selected
    if (!currentVaultId && data.length > 0) {
      setCurrentVaultId(data[0].id);
    }
  };
  
  useEffect(() => {
    loadVaults();
  }, []);
  
  return (
    <VaultContext.Provider value={{
      currentVaultId,
      setCurrentVaultId,
      vaults,
      loadVaults
    }}>
      {children}
    </VaultContext.Provider>
  );
};

// Custom hook for consuming context
export const useVault = () => {
  const context = useContext(VaultContext);
  if (!context) {
    throw new Error('useVault must be used within VaultProvider');
  }
  return context;
};
```

### TypeScript Best Practices

#### Strict Types
```typescript
// ✅ GOOD: Explicit types
interface Task {
  id: string;
  title: string;
  completed: boolean;
  dueDate: string | null;  // Explicit nullable
}

// ✅ GOOD: Type guards
function isTask(obj: any): obj is Task {
  return (
    typeof obj.id === 'string' &&
    typeof obj.title === 'string' &&
    typeof obj.completed === 'boolean'
  );
}

// ❌ BAD: any types
function processData(data: any) {
  // No type safety
}

// ✅ GOOD: Generic constraints
function findById<T extends { id: string }>(items: T[], id: string): T | undefined {
  return items.find(item => item.id === id);
}
```

#### Enums vs Union Types
```typescript
// ✅ GOOD: Union type for simple cases
type BlockType = 'FORMULA' | 'TASK' | 'EVENT' | 'SUMMARY';

// ✅ GOOD: Enum for complex cases
enum SyncStatus {
  IDLE = 'idle',
  SYNCING = 'syncing',
  SUCCESS = 'success',
  ERROR = 'error'
}

// Usage
const status: SyncStatus = SyncStatus.IDLE;
```

#### Avoid non-null assertions
```typescript
// ❌ BAD: Non-null assertion
const module = modules.find(m => m.id === id)!;  // Might crash!

// ✅ GOOD: Proper null check
const module = modules.find(m => m.id === id);
if (!module) {
  console.error('Module not found');
  return;
}
// Now safely use module
```

---

## 🔷 Cross-Platform Development {#cross-platform}

### Path Handling

```cpp
// ✅ GOOD: Always use std::filesystem::path
#include <filesystem>

namespace fs = std::filesystem;

fs::path vaultPath = "C:/Users/Niklas/Obsidian";  // Works on Windows
fs::path configPath = fs::path(getAppDataPath()) / "config.json";

// Platform-agnostic path joining
fs::path notePath = vaultPath / "Mathe" / "Note.md";

// ❌ BAD: Hardcoded separators
std::string path = vaultPath + "/" + module + "/" + filename;  // Breaks on Windows!
```

### Platform Detection

```cpp
// Platform macros
#ifdef _WIN32
    // Windows-specific code
    #include <windows.h>
#elif __APPLE__
    // macOS-specific code
    #include <TargetConditionals.h>
#elif __linux__
    // Linux-specific code
#endif

// Better: Use helper functions
inline std::string getPlatformName() {
#ifdef _WIN32
    return "Windows";
#elif __APPLE__
    return "macOS";
#elif __linux__
    return "Linux";
#else
    return "Unknown";
#endif
}
```

### Line Endings

```cpp
// ✅ GOOD: Use std::endl for platform-appropriate line endings
std::ofstream file(path);
file << "Line 1" << std::endl;
file << "Line 2" << std::endl;

// Or use '\n' and let filesystem handle it
file << "Line 1\n";
```

### File Permissions

```cpp
// Windows and Unix have different permission models
#include <filesystem>

// ✅ GOOD: Use filesystem permissions (cross-platform)
namespace fs = std::filesystem;

fs::permissions(path, fs::perms::owner_read | fs::perms::owner_write);

// Check if readable
if ((fs::status(path).permissions() & fs::perms::owner_read) != fs::perms::none) {
    // Can read
}
```

---

## 🔷 Git Workflow {#git-workflow}

### ⚠️ CRITICAL RULE - Feature Branch Workflow

**IMPORTANT:** Always work on feature branches, NEVER directly on main!

- `main` branch contains ONLY fully tested and working code
- Create a new branch for EVERY feature/step
- Merge to main ONLY after complete testing
- This ensures main is always stable and deployable

### Branch Strategy

```bash
# Main branch
main        # Production-ready code ONLY - always stable!

# Feature branches (one per step/feature)
feature/step-1-project-setup
feature/step-6-markdown-parser
feature/google-calendar-sync

# Bug fix branches
fix/file-watcher-crash
fix/frontend-cors-error

# Release branches (optional)
release/v1.0.0
```

### Commit Messages

**Format:** `<type>(<scope>): <subject>`

**Types:**
- `feat`: New feature
- `fix`: Bug fix
- `docs`: Documentation
- `style`: Formatting, no code change
- `refactor`: Code restructuring
- `perf`: Performance improvement
- `test`: Adding tests
- `chore`: Tooling, dependencies

**Examples:**
```
feat(parser): add formula extraction from markdown blocks
fix(watcher): prevent infinite loop on file changes
docs(readme): add installation instructions for Windows
refactor(backend): extract HTTP server to separate class
test(scanner): add tests for edge cases in path extraction
chore(deps): update electron to v28.1.0
```

### Workflow

**ALWAYS follow this workflow for every feature/step:**

```bash
# 1. Start new feature - CREATE BRANCH
git checkout main
git pull origin main
git checkout -b feature/step-1-project-setup

# 2. Work on feature - MAKE CHANGES
# ... implement feature
git add <files>
git commit -m "feat(setup): add project structure"

# 3. More commits as you work...
git commit -m "chore(setup): add CMakeLists.txt"
git commit -m "docs(setup): add README files"

# 4. TESTING - Test everything thoroughly!
# Run all tests, verify everything works
# DO NOT MERGE until testing is complete!

# 5. Ready to merge - ONLY AFTER COMPLETE TESTING
git checkout main
git pull origin main
git checkout feature/step-1-project-setup
git rebase main  # Rebase on latest main

# 6. Merge to main (only if all tests pass!)
git checkout main
git merge feature/step-1-project-setup
git push origin main

# 7. Delete feature branch
git branch -d feature/step-1-project-setup
```

**Key Points:**
- ✅ ALWAYS create a feature branch before starting work
- ✅ ONLY merge to main after COMPLETE testing
- ✅ Main branch is always stable and working
- ❌ NEVER work directly on main
- ❌ NEVER merge untested code

---

## 🔷 Documentation Standards {#documentation}

### Code Comments

```cpp
/**
 * @brief Extracts content blocks from markdown document
 * 
 * Searches for patterns like #Formel=Mathe ... ---- and extracts
 * the content between the tag and the delimiter.
 * 
 * @param doc Parsed markdown document
 * @param sourceFile Path to source file (for backlinks)
 * @return Vector of extracted content blocks
 * @throws std::runtime_error if document is invalid
 * 
 * @example
 * auto blocks = extractor.extract(doc, "/vault/Mathe/Note.md");
 * for (const auto& block : blocks) {
 *     std::cout << block.type << ": " << block.content << std::endl;
 * }
 */
std::vector<ContentBlock> extract(
    const MarkdownDocument& doc,
    const std::filesystem::path& sourceFile
);
```

### README Files

Every major directory should have a README:

```markdown
# Backend Module

C++ backend providing file scanning, markdown parsing, and Google API integration.

## Structure

- `include/` - Header files
- `src/` - Implementation files
- `external/` - Third-party libraries
- `tests/` - Unit tests

## Building

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Testing

```bash
cd build
ctest
```

## Dependencies

- nlohmann/json (header-only)
- cpp-httplib (header-only)
- libcurl (system)
- SQLite3 (system)
- efsw (submodule)
```

### API Documentation

Document all public endpoints:

```markdown
## POST /api/scan-vault

Scans an Obsidian vault directory for markdown files.

**Request:**
```json
{
  "path": "/Users/niklas/Obsidian/Uni"
}
```

**Response:**
```json
{
  "data": [
    {
      "path": "Mathe/Note.md",
      "filename": "Note.md",
      "size": 1024,
      "modified": "2025-01-10T10:00:00Z",
      "module": "Mathe"
    }
  ]
}
```

**Errors:**
- `400`: Invalid path
- `404`: Path does not exist
- `500`: Internal server error
```

---

## 🔷 Error Handling {#error-handling}

### C++ Backend

```cpp
// Custom exception types
class VaultException : public std::runtime_error {
public:
    explicit VaultException(const std::string& msg)
        : std::runtime_error(msg) {}
};

class ParseException : public std::runtime_error {
public:
    explicit ParseException(const std::string& msg, const std::filesystem::path& file)
        : std::runtime_error(msg + ": " + file.string()), file_(file) {}
    
    const std::filesystem::path& file() const { return file_; }
    
private:
    std::filesystem::path file_;
};

// Usage
void parseFile(const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) {
        throw ParseException("File not found", path);
    }
    
    // ... parsing logic
    
    if (/* parse error */) {
        throw ParseException("Invalid markdown syntax", path);
    }
}

// Catch and convert to HTTP error
try {
    auto result = parseFile(path);
    sendJsonResponse(res, result);
} catch (const ParseException& e) {
    sendJsonError(res, 400, e.what());
} catch (const std::exception& e) {
    sendJsonError(res, 500, "Internal error: " + std::string(e.what()));
}
```

### Frontend

```typescript
// Centralized error handling
class ApiError extends Error {
  constructor(
    message: string,
    public statusCode: number,
    public endpoint: string
  ) {
    super(message);
    this.name = 'ApiError';
  }
}

// In service
async request<T>(endpoint: string, options?: RequestInit): Promise<T> {
  try {
    const response = await fetch(`${this.baseUrl}${endpoint}`, options);
    const data = await response.json();
    
    if (!response.ok) {
      throw new ApiError(
        data.error || 'Request failed',
        response.status,
        endpoint
      );
    }
    
    return data.data;
  } catch (err) {
    if (err instanceof ApiError) {
      throw err;
    }
    
    // Network error
    throw new ApiError(
      'Network error: ' + err.message,
      0,
      endpoint
    );
  }
}

// In component
const handleSync = async () => {
  try {
    await BackendService.syncGoogle();
    showSuccessMessage('Sync erfolgreich');
  } catch (err) {
    if (err instanceof ApiError) {
      if (err.statusCode === 401) {
        showErrorMessage('Bitte neu anmelden');
      } else if (err.statusCode === 0) {
        showErrorMessage('Keine Verbindung zum Backend');
      } else {
        showErrorMessage(err.message);
      }
    }
  }
};
```

---

## 🔷 Performance Guidelines {#performance}

### Backend Performance

#### Async I/O (Optional, Advanced)
```cpp
// For high-performance scenarios, consider async I/O
#include <future>

std::vector<std::future<FileMetadata>> futures;

for (const auto& path : filePaths) {
    futures.push_back(std::async(std::launch::async, [path]() {
        return parseFile(path);
    }));
}

// Collect results
std::vector<FileMetadata> results;
for (auto& future : futures) {
    results.push_back(future.get());
}
```

#### Database Indexing
```sql
-- SQLite indexes for fast lookup
CREATE INDEX idx_sync_local_id ON synced_tasks(local_id);
CREATE INDEX idx_sync_google_id ON synced_tasks(google_id);
CREATE INDEX idx_events_category ON events(category);
```

#### Memory Management
```cpp
// ✅ GOOD: Clear vectors when done
std::vector<FileMetadata> files = scanVault(path);
processFiles(files);
files.clear();  // Free memory
files.shrink_to_fit();  // Release capacity

// ✅ GOOD: Use string_view for read-only strings (C++17)
void processTitle(std::string_view title) {
    // No copy, just reference
}
```

### Frontend Performance

#### Lazy Loading
```typescript
// Code splitting with React.lazy
const ModuleDetail = React.lazy(() => import('./components/ModuleDetail'));
const Analytics = React.lazy(() => import('./components/Analytics'));

<Suspense fallback={<Spinner />}>
  <Route path="/module/:id" element={<ModuleDetail />} />
  <Route path="/analytics" element={<Analytics />} />
</Suspense>
```

#### Memoization
```typescript
// Expensive computation
const filteredTasks = useMemo(() => {
  return tasks.filter(task => 
    task.category === selectedModule &&
    !task.completed
  );
}, [tasks, selectedModule]);

// Prevent unnecessary re-renders
const TaskItem = React.memo<TaskItemProps>(({ task, onToggle }) => {
  return (
    <div onClick={() => onToggle(task.id)}>
      {task.title}
    </div>
  );
});
```

#### Debouncing
```typescript
import { useDebouncedCallback } from 'use-debounce';

const SearchBar = () => {
  const [query, setQuery] = useState('');
  
  const debouncedSearch = useDebouncedCallback(
    (value: string) => {
      BackendService.search(value).then(setResults);
    },
    500  // 500ms delay
  );
  
  return (
    <input
      value={query}
      onChange={(e) => {
        setQuery(e.target.value);
        debouncedSearch(e.target.value);
      }}
    />
  );
};
```

---

## 🔷 Security Best Practices {#security}

### Input Validation

```cpp
// ✅ GOOD: Validate paths
bool isValidVaultPath(const std::filesystem::path& path) {
    // Check if path exists
    if (!std::filesystem::exists(path)) {
        return false;
    }
    
    // Check if it's a directory
    if (!std::filesystem::is_directory(path)) {
        return false;
    }
    
    // Prevent path traversal
    auto canonical = std::filesystem::canonical(path);
    if (canonical.string().find("..") != std::string::npos) {
        return false;
    }
    
    return true;
}
```

### OAuth Token Security

```cpp
// ✅ GOOD: Encrypt tokens before saving
#include <openssl/aes.h>

std::string encryptToken(const std::string& token, const std::string& key) {
    // Use AES-256 encryption
    // Implementation details...
}

std::string decryptToken(const std::string& encrypted, const std::string& key) {
    // Decrypt with AES-256
    // Implementation details...
}

// Save encrypted
void saveTokens(const OAuthTokens& tokens) {
    std::string key = getDeviceKey();  // Derived from device ID
    
    json data;
    data["access_token"] = encryptToken(tokens.accessToken, key);
    data["refresh_token"] = encryptToken(tokens.refreshToken, key);
    
    writeFile(getTokenPath(), data.dump());
}
```

### SQL Injection Prevention

```cpp
// ✅ GOOD: Use prepared statements (SQLite example)
sqlite3_stmt* stmt;
const char* sql = "INSERT INTO synced_tasks (local_id, google_id) VALUES (?, ?)";

sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
sqlite3_bind_text(stmt, 1, localId.c_str(), -1, SQLITE_TRANSIENT);
sqlite3_bind_text(stmt, 2, googleId.c_str(), -1, SQLITE_TRANSIENT);
sqlite3_step(stmt);
sqlite3_finalize(stmt);

// ❌ BAD: String concatenation
std::string sql = "INSERT INTO synced_tasks VALUES ('" + localId + "', '" + googleId + "')";
// Vulnerable to SQL injection!
```

---

## 🔷 Testing Standards {#testing}

### Unit Test Structure

```cpp
// tests/file_scanner_test.cpp
#include <gtest/gtest.h>
#include "file_scanner.h"
#include <filesystem>

class FileScannerTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create test vault
        testVaultPath_ = std::filesystem::temp_directory_path() / "test_vault";
        std::filesystem::create_directories(testVaultPath_ / "Mathe");
        
        // Create test file
        std::ofstream file(testVaultPath_ / "Mathe" / "test.md");
        file << "# Test Note\n";
        file.close();
    }
    
    void TearDown() override {
        // Cleanup
        std::filesystem::remove_all(testVaultPath_);
    }
    
    std::filesystem::path testVaultPath_;
    studycenter::FileScanner scanner_;
};

TEST_F(FileScannerTest, FindsMarkdownFiles) {
    auto files = scanner_.scanVault(testVaultPath_);
    
    ASSERT_EQ(files.size(), 1);
    EXPECT_EQ(files[0].filename, "test.md");
    EXPECT_EQ(files[0].module, "Mathe");
}

TEST_F(FileScannerTest, ThrowsOnInvalidPath) {
    EXPECT_THROW(
        scanner_.scanVault("/nonexistent/path"),
        std::filesystem::filesystem_error
    );
}
```

### Integration Tests

```typescript
// tests/integration/backend.test.ts
describe('Backend Integration', () => {
  let backend: ChildProcess;
  
  beforeAll(async () => {
    // Start backend
    backend = spawn('./backend/build/StudyCenterBackend');
    
    // Wait for ready
    await new Promise(resolve => setTimeout(resolve, 1000));
  });
  
  afterAll(() => {
    backend.kill();
  });
  
  it('should respond to health check', async () => {
    const response = await fetch('http://localhost:8765/health');
    const data = await response.json();
    
    expect(data.status).toBe('ok');
  });
  
  it('should scan vault', async () => {
    const response = await fetch('http://localhost:8765/api/scan-vault', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ path: './test_data/vault' })
    });
    
    const data = await response.json();
    
    expect(data.data).toBeInstanceOf(Array);
    expect(data.data.length).toBeGreaterThan(0);
  });
});
```

### Test Coverage Goals

- **Backend:** >80% code coverage
- **Frontend:** >70% code coverage
- **All critical paths:** 100% coverage
- **Edge cases:** Thoroughly tested

---

## ✅ Code Review Checklist

Before submitting code for review:

- [ ] Code compiles on Windows AND macOS
- [ ] All tests pass
- [ ] No compiler warnings
- [ ] Code follows style guidelines
- [ ] Comments are clear and helpful
- [ ] Error handling is robust
- [ ] No hardcoded paths/values
- [ ] Performance is acceptable
- [ ] Security concerns addressed
- [ ] Documentation updated
- [ ] Commit messages are clear

---

**Remember:** These are guidelines, not strict rules. Use judgment, and when in doubt, ask Niklas! 🚀
