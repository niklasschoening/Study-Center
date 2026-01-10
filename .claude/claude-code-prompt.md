# Claude Code Prompt - Study-Center Projekt

## 🎯 Projekt-Kontext

Du arbeitest an **Study-Center**, einer Cross-Platform Desktop-App (Windows & macOS) mit C++ Backend und Electron/React Frontend. Die App ist ein intelligentes Studienmanagement-System für Obsidian-Vaults.

**Wichtigste Infos:**
- **Zielplattformen:** Windows 10+ und macOS 11+
- **Backend:** C++17/20, CMake, Cross-Platform
- **Frontend:** Electron, React, TypeScript
- **User:** Niklas, 18, duales Studium Embedded Systems bei DHBW Stuttgart
- **Vault-Struktur:** `Vault/Module/UnterOrdner/Dateien.md`

---

## 📚 Vorhandene Dokumentation

**Lies diese Dateien ZUERST:**
1. `documentation.md` → Vollständige Architektur-Dokumentation
2. `dev-steps.md` → Schritt-für-Schritt Entwicklungsplan
3. `best-practices.md` → Coding Guidelines & Standards

**Bei Unsicherheit:**
- Immer Niklas fragen bevor du große Architektur-Entscheidungen triffst
- Lieber einmal mehr nachfragen als einfach machen (User Preference!)

---

## 🛠️ Development Workflow

### Bevor du mit einem Step startest:

1. **Lies den entsprechenden Step in `dev-steps.md`**
   - Verstehe die Ziele
   - Check die Deliverables
   - Note dir die Testing-Kriterien

2. **Check Dependencies:**
   - Welche vorherigen Steps müssen fertig sein?
   - Sind alle benötigten Libraries verfügbar?

3. **Frage Niklas:**
   - "Soll ich jetzt mit Step X anfangen?"
   - "Gibt es spezielle Wünsche für Step X?"

### Während der Entwicklung:

**Code-Struktur:**
- Halte dich an die Projekt-Struktur in `documentation.md`
- Nutze die bestehenden Namenskonventionen
- Kommentare auf Englisch, User-facing Texte auf Deutsch

**Platform-Awareness:**
- Nutze `std::filesystem` für Pfade (NIEMALS hardcoded `/` oder `\`)
- Teste, ob Code auf Windows UND macOS kompiliert
- Platform-spezifische Teile mit `#ifdef _WIN32` / `#ifdef __APPLE__`

**Error Handling:**
- Immer Error-Handling einbauen
- Logs sollen informativ sein
- Fehler an Frontend weitergeben (JSON mit `{error: "message"}`)

### Nach Completion eines Steps:

1. **Testing:**
   - Führe die Tests aus `dev-steps.md` durch
   - Dokumentiere Ergebnisse

2. **Code Review:**
   - Zeige Niklas den Code
   - Warte auf Feedback bevor du weitermachst

3. **Commit:**
   - Sinnvolle Commit Messages (Englisch)
   - Format: `feat(module): add feature X` oder `fix(parser): handle edge case Y`

---

## 💻 Tech-Stack Guidelines

### C++ Backend

**Compiler:**
- **Windows:** MSVC (Visual Studio 2022)
- **macOS:** Clang (Xcode Command Line Tools)
- **C++ Standard:** C++17 minimum, C++20 preferred

**Build System:**
```cmake
cmake_minimum_required(VERSION 3.20)
project(StudyCenterBackend)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Platform detection
if(WIN32)
    # Windows-specific flags
    add_compile_definitions(_WIN32_WINNT=0x0A00)
elseif(APPLE)
    # macOS-specific flags
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0")
endif()

# Dependencies
find_package(CURL REQUIRED)
find_package(SQLite3 REQUIRED)

# Include header-only libs
include_directories(external/json/include)
include_directories(external/httplib)

# efsw (File Watcher)
add_subdirectory(external/efsw)

# Executable
add_executable(StudyCenterBackend
    src/main.cpp
    src/file_scanner.cpp
    # ... more files
)

target_link_libraries(StudyCenterBackend
    CURL::libcurl
    SQLite::SQLite3
    efsw
)
```

**Code-Style:**
- Class names: `PascalCase`
- Function names: `camelCase`
- Member variables: `camelCase_` (trailing underscore)
- Constants: `UPPER_SNAKE_CASE`
- Namespaces: `lowercase`

**Header Guards:**
```cpp
#ifndef STUDYCENTER_FILE_SCANNER_H
#define STUDYCENTER_FILE_SCANNER_H

// ... content

#endif // STUDYCENTER_FILE_SCANNER_H
```

**Example Class:**
```cpp
// include/file_scanner.h
#pragma once
#include <filesystem>
#include <vector>
#include <string>

namespace studycenter {

struct FileMetadata {
    std::filesystem::path path;
    std::string filename;
    size_t size;
    std::string modifiedDate;
    std::string module;
};

class FileScanner {
public:
    FileScanner() = default;
    ~FileScanner() = default;
    
    // Scan vault and return all .md files
    std::vector<FileMetadata> scanVault(const std::filesystem::path& vaultPath);
    
private:
    bool isMarkdownFile(const std::filesystem::path& path) const;
    std::string extractModule(const std::filesystem::path& path) const;
};

} // namespace studycenter
```

**Platform-Specific Code:**
```cpp
#include <iostream>

#ifdef _WIN32
    #include <windows.h>
    std::string getAppDataPath() {
        char* appData;
        size_t len;
        _dupenv_s(&appData, &len, "APPDATA");
        std::string path(appData);
        free(appData);
        return path + "\\StudyCenter\\";
    }
#elif __APPLE__
    #include <unistd.h>
    #include <pwd.h>
    std::string getAppDataPath() {
        const char* home = getenv("HOME");
        return std::string(home) + "/Library/Application Support/StudyCenter/";
    }
#endif
```

---

### Electron Frontend

**TypeScript Config:**
```json
{
  "compilerOptions": {
    "target": "ES2020",
    "module": "ESNext",
    "lib": ["ES2020", "DOM"],
    "jsx": "react",
    "strict": true,
    "esModuleInterop": true,
    "skipLibCheck": true,
    "forceConsistentCasingInFileNames": true,
    "moduleResolution": "node",
    "resolveJsonModule": true,
    "allowSyntheticDefaultImports": true
  },
  "include": ["src/**/*"],
  "exclude": ["node_modules", "dist"]
}
```

**Code-Style:**
- Components: `PascalCase.tsx`
- Services: `camelCase.ts`
- Hooks: `use<Name>.ts`
- Types/Interfaces: `PascalCase`

**Example Component:**
```typescript
// src/components/Dashboard.tsx
import React, { useEffect, useState } from 'react';
import { BackendService } from '../services/BackendService';
import { Module } from '../models/Module';
import { ModuleCard } from './ModuleCard';

interface DashboardProps {
  vaultId: string;
}

export const Dashboard: React.FC<DashboardProps> = ({ vaultId }) => {
  const [modules, setModules] = useState<Module[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);
  
  useEffect(() => {
    loadModules();
  }, [vaultId]);
  
  const loadModules = async () => {
    try {
      setLoading(true);
      const data = await BackendService.getModules(vaultId);
      setModules(data);
    } catch (err) {
      setError(err.message);
    } finally {
      setLoading(false);
    }
  };
  
  if (loading) return <div>Loading...</div>;
  if (error) return <div>Error: {error}</div>;
  
  return (
    <div className="dashboard p-6">
      <h1 className="text-3xl font-bold mb-6">Deine Fächer</h1>
      
      <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-4">
        {modules.map(module => (
          <ModuleCard key={module.name} module={module} />
        ))}
      </div>
    </div>
  );
};
```

**Service Pattern:**
```typescript
// src/services/BackendService.ts
class BackendService {
  private baseUrl = 'http://localhost:8765/api';
  
  private async request<T>(
    endpoint: string, 
    options?: RequestInit
  ): Promise<T> {
    const response = await fetch(`${this.baseUrl}${endpoint}`, {
      ...options,
      headers: {
        'Content-Type': 'application/json',
        ...options?.headers
      }
    });
    
    if (!response.ok) {
      const error = await response.json();
      throw new Error(error.error || 'Request failed');
    }
    
    return response.json();
  }
  
  async scanVault(path: string): Promise<FileMetadata[]> {
    return this.request<FileMetadata[]>('/scan-vault', {
      method: 'POST',
      body: JSON.stringify({ path })
    });
  }
  
  async getModules(vaultId: string): Promise<Module[]> {
    return this.request<Module[]>(`/vaults/${vaultId}/modules`);
  }
}

export default new BackendService();
```

---

## 🧪 Testing Guidelines

### C++ Unit Tests (Google Test)

```cpp
// tests/file_scanner_test.cpp
#include <gtest/gtest.h>
#include "file_scanner.h"

using namespace studycenter;

TEST(FileScannerTest, ScanEmptyDirectory) {
    FileScanner scanner;
    auto files = scanner.scanVault("/tmp/empty_vault");
    EXPECT_TRUE(files.empty());
}

TEST(FileScannerTest, ScanFindsMarkdownFiles) {
    FileScanner scanner;
    auto files = scanner.scanVault("test_data/test_vault");
    EXPECT_GT(files.size(), 0);
    
    // Check first file is .md
    EXPECT_TRUE(files[0].filename.ends_with(".md"));
}

TEST(FileScannerTest, ExtractsModuleFromPath) {
    FileScanner scanner;
    auto files = scanner.scanVault("test_data/test_vault");
    
    // Vault/Mathe/Note.md → module should be "Mathe"
    auto mathFile = std::find_if(files.begin(), files.end(), 
        [](const auto& f) { return f.path.string().find("Mathe") != std::string::npos; });
    
    ASSERT_NE(mathFile, files.end());
    EXPECT_EQ(mathFile->module, "Mathe");
}
```

### Frontend Tests (Jest + React Testing Library)

```typescript
// src/components/__tests__/Dashboard.test.tsx
import { render, screen, waitFor } from '@testing-library/react';
import { Dashboard } from '../Dashboard';
import { BackendService } from '../../services/BackendService';

jest.mock('../../services/BackendService');

describe('Dashboard', () => {
  it('renders loading state initially', () => {
    render(<Dashboard vaultId="test-vault" />);
    expect(screen.getByText('Loading...')).toBeInTheDocument();
  });
  
  it('displays modules after loading', async () => {
    const mockModules = [
      { name: 'Mathe', noteCount: 10, openTaskCount: 5 },
      { name: 'Physik', noteCount: 8, openTaskCount: 2 }
    ];
    
    BackendService.getModules.mockResolvedValue(mockModules);
    
    render(<Dashboard vaultId="test-vault" />);
    
    await waitFor(() => {
      expect(screen.getByText('Mathe')).toBeInTheDocument();
      expect(screen.getByText('Physik')).toBeInTheDocument();
    });
  });
  
  it('displays error message on failure', async () => {
    BackendService.getModules.mockRejectedValue(new Error('Network error'));
    
    render(<Dashboard vaultId="test-vault" />);
    
    await waitFor(() => {
      expect(screen.getByText(/Error.*Network error/)).toBeInTheDocument();
    });
  });
});
```

---

## 🐛 Debugging

### C++ Backend Debugging

**Print Debugging:**
```cpp
#include <iostream>

// Use std::cerr for errors (goes to stderr)
std::cerr << "Error: Failed to open file " << filePath << std::endl;

// Use std::cout for info logs
std::cout << "Scanning vault: " << vaultPath << std::endl;

// Better: Use a logging library (spdlog)
#include <spdlog/spdlog.h>

spdlog::info("Scanning vault: {}", vaultPath.string());
spdlog::error("Failed to parse file: {}", filePath.string());
```

**VSCode Debugging (macOS/Linux):**
```json
// .vscode/launch.json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Debug C++ Backend",
      "type": "cppdbg",
      "request": "launch",
      "program": "${workspaceFolder}/backend/build/StudyCenterBackend",
      "args": [],
      "stopAtEntry": false,
      "cwd": "${workspaceFolder}/backend",
      "environment": [],
      "externalConsole": false,
      "MIMode": "lldb"  // or "gdb" on Linux
    }
  ]
}
```

**VSCode Debugging (Windows):**
```json
{
  "name": "Debug C++ Backend (Windows)",
  "type": "cppvsdbg",
  "request": "launch",
  "program": "${workspaceFolder}/backend/build/Release/StudyCenterBackend.exe",
  "args": [],
  "stopAtEntry": false,
  "cwd": "${workspaceFolder}/backend",
  "environment": [],
  "console": "externalTerminal"
}
```

### Electron Frontend Debugging

**Chrome DevTools:**
- Main Process: `--inspect` flag beim Start
- Renderer Process: F12 in App oder `webContents.openDevTools()`

**VSCode Debugging:**
```json
{
  "name": "Debug Electron Main",
  "type": "node",
  "request": "launch",
  "cwd": "${workspaceFolder}/frontend",
  "runtimeExecutable": "${workspaceFolder}/frontend/node_modules/.bin/electron",
  "runtimeArgs": [".", "--inspect=5858"],
  "protocol": "inspector"
}
```

---

## 🚨 Häufige Fehler & Lösungen

### 1. **Path Separator Issues**
**Problem:** Hardcoded `\` oder `/` in Pfaden  
**Lösung:** Immer `std::filesystem::path` nutzen
```cpp
// ❌ FALSCH
std::string path = vaultPath + "/Mathe/note.md";

// ✅ RICHTIG
auto path = std::filesystem::path(vaultPath) / "Mathe" / "note.md";
```

### 2. **CORS Errors im Frontend**
**Problem:** Browser blockt Requests zu Backend  
**Lösung:** CORS Headers im C++ Backend
```cpp
// cpp-httplib
svr.set_post_routing_handler([](const auto& req, auto& res) {
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
});
```

### 3. **Backend Binary nicht gefunden**
**Problem:** Electron findet Backend nicht  
**Lösung:** Absoluter Pfad + Platform Check
```typescript
import path from 'path';
import { app } from 'electron';

const isWindows = process.platform === 'win32';
const isDev = !app.isPackaged;

const backendPath = isDev
  ? path.join(__dirname, '../../backend/build/Release/StudyCenterBackend.exe')
  : path.join(process.resourcesPath, 'backend', 'StudyCenterBackend.exe');

const backendBinary = isWindows ? backendPath : backendPath.replace('.exe', '');
```

### 4. **JSON Parse Errors**
**Problem:** Backend sendet invalides JSON  
**Lösung:** nlohmann/json nutzt + Error Handling
```cpp
#include <nlohmann/json.hpp>
using json = nlohmann::json;

// Sicheres Parsen
try {
    json data = json::parse(fileContent);
    std::string title = data["title"];
} catch (const json::exception& e) {
    std::cerr << "JSON parse error: " << e.what() << std::endl;
    // Send error to frontend
}
```

### 5. **File Watcher triggert zu oft**
**Problem:** Bei jedem Keystroke in Obsidian neu parsen  
**Lösung:** Debouncing
```cpp
#include <chrono>
#include <thread>

class FileWatcher {
private:
    std::chrono::steady_clock::time_point lastChange_;
    std::chrono::milliseconds debounceDelay_{500};  // 500ms
    
    void onFileChanged(const std::string& path) {
        auto now = std::chrono::steady_clock::now();
        
        if (now - lastChange_ < debounceDelay_) {
            return;  // Ignore rapid changes
        }
        
        lastChange_ = now;
        
        // Actually process file
        processFile(path);
    }
};
```

---

## 📝 Commit Message Conventions

**Format:** `<type>(<scope>): <subject>`

**Types:**
- `feat`: Neues Feature
- `fix`: Bug Fix
- `docs`: Dokumentation
- `style`: Code-Formatierung
- `refactor`: Code-Umstrukturierung
- `test`: Tests hinzufügen
- `chore`: Build-System, Dependencies

**Examples:**
```
feat(parser): add formula extraction from markdown
fix(watcher): debounce file change events
docs(readme): update installation instructions
refactor(backend): move HTTP server to separate class
test(scanner): add unit tests for module extraction
chore(deps): update electron to v28.0.0
```

---

## 🎨 UI/UX Guidelines

### Tailwind CSS Utility Classes
```tsx
// Primary Button
<button className="bg-blue-600 hover:bg-blue-700 text-white font-medium py-2 px-4 rounded-lg transition-colors">
  Erstellen
</button>

// Card
<div className="bg-white dark:bg-gray-800 rounded-lg shadow-md p-6">
  {/* Content */}
</div>

// Input
<input 
  type="text"
  className="w-full px-4 py-2 border border-gray-300 rounded-lg focus:outline-none focus:ring-2 focus:ring-blue-500"
  placeholder="Vault-Name..."
/>
```

### Dark Mode Support
```tsx
// Nutze Tailwind's dark: prefix
<div className="bg-white dark:bg-gray-900 text-gray-900 dark:text-white">
  {/* Auto dark mode based on system preferences */}
</div>
```

### Deutsche UI Texte
```typescript
const UI_TEXTS = {
  dashboard: {
    title: 'Deine Fächer',
    newNote: 'Neuer Aufschrieb',
    openFormulas: 'Formelsammlung öffnen'
  },
  tasks: {
    open: 'Offene Aufgaben',
    completed: 'Erledigt',
    dueToday: 'Heute fällig'
  },
  settings: {
    vaults: 'Vaults',
    google: 'Google Integration',
    appearance: 'Erscheinungsbild'
  }
};
```

---

## 🔒 Sicherheits-Checkliste

- [ ] OAuth Tokens verschlüsselt speichern
- [ ] Keine hardcoded Credentials
- [ ] Input Validation (Pfade, JSON)
- [ ] SQL Injection Prevention (Prepared Statements)
- [ ] HTTPS für Google API Calls
- [ ] File Permissions checken vor Zugriff
- [ ] Error Messages ohne sensitive Daten

---

## 🚀 Performance Tips

### C++ Backend
```cpp
// ✅ GOOD: Reserve memory
std::vector<FileMetadata> files;
files.reserve(estimatedSize);

// ✅ GOOD: Use const references
void processFile(const std::filesystem::path& path);

// ✅ GOOD: Move semantics
return std::move(largeObject);

// ❌ BAD: Unnecessary copies
void processFiles(std::vector<FileMetadata> files);  // Kopie!
```

### Frontend
```typescript
// ✅ GOOD: Memoize expensive computations
const sortedTasks = useMemo(() => 
  tasks.sort((a, b) => a.dueDate.localeCompare(b.dueDate)),
  [tasks]
);

// ✅ GOOD: Debounce search input
const debouncedSearch = useDebouncedCallback(
  (query) => BackendService.search(query),
  500
);

// ✅ GOOD: Virtual scrolling for large lists
import { FixedSizeList } from 'react-window';
```

---

## 📞 Kommunikation mit Niklas

**Bei Fragen:**
1. Sei spezifisch: "In Step 7, soll der ContentBlockExtractor auch `#Definition=` Tags unterstützen?"
2. Zeige Code-Snippets wenn relevant
3. Erkläre, warum du unsicher bist

**Bei Problemen:**
1. Beschreibe den Fehler genau
2. Logs/Error Messages mitschicken
3. Was hast du schon versucht?

**Bei neuen Ideen:**
1. "Ich habe eine Idee für Feature X..."
2. Kurz erklären, was der Nutzen wäre
3. Fragen ob das jetzt oder später

**Nach Steps:**
1. "Step X ist fertig!"
2. Kurze Summary: Was wurde implementiert
3. Testing-Ergebnisse
4. Nächster Step: "Soll ich mit Step Y weitermachen?"

---

## ✅ Success Criteria

**Code ist gut wenn:**
- ✅ Kompiliert auf Windows UND macOS
- ✅ Folgt den Style-Guidelines
- ✅ Hat Error Handling
- ✅ Tests sind grün
- ✅ Dokumentation/Kommentare vorhanden
- ✅ Niklas hat's reviewed

**Fertig mit einem Step wenn:**
- ✅ Alle Deliverables erfüllt
- ✅ Testing Done
- ✅ Code committed
- ✅ Niklas sagt "Ok, weiter zum nächsten Step"

---

Viel Erfolg beim Coden! 🚀  
Bei Fragen: **Immer Niklas fragen!**
