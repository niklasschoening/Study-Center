# Study-Center - Project Documentation

## 📖 Projektübersicht

**Name:** Study-Center  
**Typ:** Cross-Platform Desktop-Anwendung (Windows & macOS)  
**Zielgruppe:** Studierende (primär für duales Studium Embedded Systems)  
**Hauptfunktion:** Obsidian-basiertes Studienmanagement mit automatischer Content-Extraktion und Google-Integration

---

## 🎯 Vision & Ziele

### Vision
Ein intelligentes Studienmanagementsystem, das Obsidian als zentrale Wissensdatenbank nutzt und automatisch:
- Formelsammlungen generiert
- Tasks extrahiert und mit Google Tasks synchronisiert
- Termine erkennt und mit Google Calendar synchronisiert
- Zusammenfassungen konsolidiert
- Einen Überblick über alle Fächer/Module bietet

### Primäre Ziele
1. **Automatisierung:** Minimaler manueller Aufwand für Organisation
2. **Integration:** Nahtlose Verbindung zwischen Obsidian und Google Services
3. **Übersichtlichkeit:** Klare Darstellung des Lernfortschritts
4. **Performance:** Native App-Performance durch C++ Backend
5. **Cross-Platform:** Funktioniert auf Windows UND macOS
6. **Erweiterbarkeit:** Modularer Aufbau für zukünftige Features

---

## 🏗️ Architektur

### High-Level Übersicht

```
┌─────────────────────────────────────────────┐
│        Electron Frontend (Cross-Platform)   │
│     React + TypeScript + Tailwind CSS       │
│         Windows 10+ │ macOS 11+             │
└──────────────────┬──────────────────────────┘
                   │
            HTTP/WebSocket
                   │
┌──────────────────┴──────────────────────────┐
│       C++ Backend (Cross-Platform Core)     │
│  File Scanner │ Parser │ Google APIs        │
│    Windows MSVC │ macOS Clang │ Linux GCC   │
└──────────────────┬──────────────────────────┘
                   │
        ┌──────────┴──────────┐
        │                     │
   ┌────┴────┐         ┌──────┴──────┐
   │ Obsidian│         │   Google    │
   │  Vault  │         │  Services   │
   │ (Local) │         │   (Cloud)   │
   └─────────┘         └─────────────┘
```

### Komponenten-Übersicht

#### 1. **C++ Backend** (Cross-Platform)
**Zweck:** Core-Logik, File-I/O, API-Integration  
**Technologien:**
- **C++17/20** (Standard Library)
- **CMake** (Build System mit Platform Detection)
- **cpp-httplib** (HTTP Server - Header-only, cross-platform)
- **nlohmann/json** (JSON Parsing - Header-only)
- **libcurl** (Google API Calls - Multi-platform)
- **efsw** (File Watching - Windows/macOS/Linux)
- **SQLite** (Sync State Management - Embedded)
- **std::filesystem** (Platform-agnostic paths)

**Platform-Spezifisches:**
- Kompiliert mit MSVC (Windows) oder Clang (macOS)
- Verwendet CMake Toolchain Files für Cross-Compilation
- Binary: `StudyCenterBackend.exe` (Win) / `StudyCenterBackend` (Mac)

**Hauptmodule:**

```cpp
// File Operations
class FileScanner {
    // Uses std::filesystem - works on both platforms
    std::vector<FileMetadata> scanVault(const std::filesystem::path& vaultPath);
};

// File Watching (efsw wrapper)
class FileWatcher {
    // efsw handles platform differences (inotify/FSEvents/ReadDirectoryChanges)
    void watchDirectory(const std::filesystem::path& path);
    void onFileChanged(FileEventCallback callback);
};

// Markdown Parsing
class MarkdownParser {
    MarkdownDocument parse(const std::filesystem::path& filePath);
};

// Content Extraction
class ContentBlockExtractor {
    std::vector<ContentBlock> extract(const MarkdownDocument& doc);
};

// Generators
class FormulaCollectionGenerator {
    void generate(const std::filesystem::path& vaultPath, 
                  const std::string& category);
};

// Google APIs (libcurl - cross-platform)
class GoogleCalendarService {
    bool uploadEvent(const Event& event);
};

class GoogleTasksService {
    bool uploadTask(const Task& task);
};

// Sync Management
class SyncManager {
    void syncAll();  // Uses SQLite for state
};
```

**HTTP Server:**
- Läuft auf `localhost:8765`
- CORS enabled für Electron Frontend
- RESTful API Endpoints
- WebSocket für Live-Updates (`localhost:8766`)

**API Endpoints:**
```
GET  /health                    → Health check
GET  /api/ping                  → Test endpoint
POST /api/scan-vault            → Scan Obsidian Vault
POST /api/parse-file            → Parse single .md file
POST /api/extract-blocks        → Extract content blocks
POST /api/generate-formulas     → Generate formula collections
GET  /api/vaults/list           → List all configured vaults
POST /api/vaults/add            → Add new vault
DELETE /api/vaults/remove/:id   → Remove vault
POST /api/extract-tasks         → Extract all tasks
POST /api/extract-events        → Extract all events
POST /api/create-note           → Create new note
GET  /api/search?q=<query>      → Search notes
GET  /api/analytics             → Get statistics
POST /api/sync/google           → Trigger Google sync
GET  /api/sync/status           → Get sync status
```

---

#### 2. **Electron Frontend** (Cross-Platform)
**Zweck:** User Interface, Visualisierung, User Interaction  
**Technologien:**
- **Electron** (Desktop Framework - Windows/macOS/Linux)
- **React 18** (UI Framework)
- **TypeScript** (Type Safety)
- **Tailwind CSS** (Styling)
- **Recharts / Chart.js** (Analytics Charts)
- **React Router** (Navigation)

**Main Process (Electron):**
```typescript
// main.ts - Handles platform differences
import { app, BrowserWindow } from 'electron';
import { spawn } from 'child_process';
import path from 'path';

let backendProcess: ChildProcess;
let mainWindow: BrowserWindow;

const isWindows = process.platform === 'win32';
const isMac = process.platform === 'darwin';

const backendBinary = isWindows
  ? path.join(__dirname, '../backend/build/Release/StudyCenterBackend.exe')
  : path.join(__dirname, '../backend/build/StudyCenterBackend');

app.on('ready', () => {
  // Start C++ Backend
  backendProcess = spawn(backendBinary);
  
  // Create Window
  mainWindow = new BrowserWindow({
    width: 1200,
    height: 800,
    titleBarStyle: isMac ? 'hiddenInset' : 'default',  // Platform-specific
    webPreferences: {
      nodeIntegration: true,
      contextIsolation: false
    }
  });
  
  mainWindow.loadFile('dist/index.html');
});

app.on('quit', () => {
  backendProcess.kill();
});

// Platform-specific menu
if (isMac) {
  // macOS menu with Cmd shortcuts
} else {
  // Windows menu with Ctrl shortcuts
}
```

**Frontend Structure:**
```
frontend/src/
├── main.ts              # Electron main process
├── renderer.tsx         # React entry point
├── components/
│   ├── Dashboard.tsx    # Main dashboard
│   ├── ModuleDetail.tsx # Module detail view
│   ├── TaskList.tsx     # Task management
│   ├── EventTimeline.tsx # Calendar view
│   ├── SearchBar.tsx    # Global search
│   └── Settings.tsx     # Settings UI
├── services/
│   ├── BackendService.ts     # HTTP client for C++ backend
│   ├── WebSocketService.ts   # Live updates
│   └── GoogleAuthService.ts  # OAuth flow
├── models/
│   ├── Vault.ts
│   ├── Task.ts
│   ├── Event.ts
│   └── Module.ts
├── utils/
│   ├── dateFormat.ts
│   └── pathUtils.ts     # Platform-agnostic path handling
└── styles/
    └── globals.css      # Tailwind + custom styles
```

**Key Components:**

1. **Dashboard:**
   - Zeigt alle Fächer/Module als Kacheln
   - Metrics pro Fach (Notizen, Tasks, Events)
   - Quick Actions (Neuer Aufschrieb, etc.)

2. **Module Detail:**
   - Tabs: Notizen, Formelsammlung, Tasks, Termine, Zusammenfassung
   - "In Obsidian öffnen" Button
   - Filter & Sort

3. **Task Management:**
   - Liste aller Tasks (Todo/Done getrennt)
   - Filter nach Fach, Due Date
   - Sync-Status mit Google Tasks

4. **Event Timeline:**
   - Chronologische Liste von Terminen
   - Sync-Status mit Google Calendar

5. **Search:**
   - Global Search über alle Notizen
   - Filter nach Typ, Fach, Datum

6. **Settings:**
   - Vault Management
   - Google OAuth
   - Templates
   - Appearance (Theme)

---

#### 3. **Data Models**

**Vault:**
```typescript
interface Vault {
  id: string;              // UUID
  name: string;            // "Uni DHBW"
  path: string;            // Absolute path (platform-specific)
  created: string;         // ISO timestamp
}
```

**Module:**
```typescript
interface Module {
  name: string;            // "Mathe", "Physik", etc.
  vaultId: string;
  noteCount: number;
  openTaskCount: number;
  nextEvent: Event | null;
  lastUpdated: string;
}
```

**FileMetadata:**
```typescript
interface FileMetadata {
  path: string;            // Relative to vault root
  filename: string;
  size: number;            // Bytes
  modified: string;        // ISO timestamp
  module: string;          // Extracted from folder structure
}
```

**ContentBlock:**
```typescript
enum BlockType {
  FORMULA = 'FORMULA',
  TASK = 'TASK',
  EVENT = 'EVENT',
  SUMMARY = 'SUMMARY'
}

interface ContentBlock {
  type: BlockType;
  category: string;        // Fach/Module
  content: string;         // Raw content
  sourceFile: string;      // Relative path
  lineNumber: number;
}
```

**Task:**
```typescript
interface Task {
  id: string;              // UUID
  title: string;
  description: string;
  category: string;        // Fach
  dueDate: string | null;  // ISO date or null
  completed: boolean;
  sourceFile: string;
  googleTaskId: string | null;  // For sync
}
```

**Event:**
```typescript
interface Event {
  id: string;
  title: string;
  category: string;
  startTime: string;       // ISO 8601
  durationMinutes: number;
  sourceFile: string;
  googleEventId: string | null;
}
```

---

## 📁 Dateistruktur

### Vault-Struktur (Obsidian)
```
Vault/
├── Mathe/
│   ├── Komplexe_Zahlen.md
│   ├── Lineare_Algebra.md
│   ├── _auto_generated/
│   │   ├── Formelsammlung_Mathe.md     # Auto-generated
│   │   └── Zusammenfassung_Mathe.md    # Auto-generated
│   └── Übungen/
│       └── Übungsblatt_1.md
├── Physik/
│   ├── Mechanik.md
│   └── _auto_generated/
│       └── Formelsammlung_Physik.md
└── Programmieren/
    ├── C++_Basics.md
    └── Arduino_ESP32.md
```

**Notiz-Format mit Tags:**
```markdown
---
title: Komplexe Zahlen Grundlagen
date: 2025-01-10
module: Mathe
tags: [komplex, algebra]
---

# Komplexe Zahlen

Eine komplexe Zahl z = a + bi...

#Formel=Mathe
Betrag: |z| = √(a² + b²)
Argument: arg(z) = arctan(b/a)
----

#Task=Mathe
- [ ] Übungsblatt 3 lösen @2025-01-12
Aufgaben 1-5 durcharbeiten
----

#Termin=Mathe
Klausur Lineare Algebra
2025-01-20 10:00 +2h
Raum A301
----

#Zusammenfassung=Mathe
Komplexe Zahlen erweitern die reellen Zahlen um die imaginäre Einheit i.
Rechenregeln: Addition komponentenweise, Multiplikation mit Binomischen Formeln.
----
```

### Projekt-Struktur
```
StudyCenter/
├── backend/                    # C++ Backend
│   ├── CMakeLists.txt          # Cross-platform build config
│   ├── include/
│   │   ├── file_scanner.h
│   │   ├── markdown_parser.h
│   │   ├── content_extractor.h
│   │   ├── formula_generator.h
│   │   ├── task_extractor.h
│   │   ├── event_extractor.h
│   │   ├── file_watcher.h
│   │   ├── ipc_server.h
│   │   ├── google_calendar.h
│   │   ├── google_tasks.h
│   │   └── sync_manager.h
│   ├── src/
│   │   ├── main.cpp
│   │   ├── file_scanner.cpp
│   │   ├── markdown_parser.cpp
│   │   ├── content_extractor.cpp
│   │   ├── formula_generator.cpp
│   │   ├── task_extractor.cpp
│   │   ├── event_extractor.cpp
│   │   ├── file_watcher.cpp
│   │   ├── ipc_server.cpp
│   │   ├── google_calendar.cpp
│   │   ├── google_tasks.cpp
│   │   └── sync_manager.cpp
│   ├── external/               # Third-party libraries
│   │   ├── json/               # nlohmann/json (header-only)
│   │   ├── httplib/            # cpp-httplib (header-only)
│   │   ├── efsw/               # File watcher
│   │   ├── curl/               # libcurl
│   │   └── sqlite/             # SQLite
│   └── build/                  # Build output (gitignored)
│       ├── Release/            # Windows
│       │   └── StudyCenterBackend.exe
│       └── StudyCenterBackend  # macOS/Linux
├── frontend/                   # Electron + React
│   ├── package.json
│   ├── tsconfig.json
│   ├── webpack.config.js
│   ├── public/
│   │   ├── index.html
│   │   └── assets/
│   └── src/
│       ├── main.ts
│       ├── renderer.tsx
│       ├── components/
│       ├── services/
│       ├── models/
│       ├── utils/
│       └── styles/
├── shared/                     # Shared between backend & frontend
│   └── api-schema.json         # API contract
├── docs/                       # Documentation
│   ├── dev-steps.md            # This file
│   ├── documentation.md        # Architecture docs
│   ├── claude-code-prompt.md   # Instructions for Claude Code
│   └── best-practices.md       # Coding guidelines
├── build/                      # App icons & resources
│   ├── icon.icns               # macOS
│   └── icon.ico                # Windows
├── .github/workflows/          # CI/CD (optional)
│   ├── build-windows.yml
│   └── build-macos.yml
├── README.md
├── LICENSE
└── .gitignore
```

---

## 🔄 Workflow & Data Flow

### 1. **App Startup**
```
User startet App
    ↓
Electron Main Process startet
    ↓
C++ Backend wird gestartet (spawn)
    ↓
Backend startet HTTP Server (Port 8765)
    ↓
Backend startet WebSocket Server (Port 8766)
    ↓
Frontend (React) lädt
    ↓
Frontend connected zu Backend (/health check)
    ↓
Dashboard wird angezeigt
```

### 2. **Vault Scanning**
```
User öffnet App / wechselt Vault
    ↓
Frontend: POST /api/scan-vault {path: "..."}
    ↓
Backend: FileScanner scannt Verzeichnis
    ↓
Backend: MarkdownParser parst alle .md Files
    ↓
Backend: ContentBlockExtractor findet #Formel, #Task, etc.
    ↓
Backend: Response mit allen Files & Blocks
    ↓
Frontend: Zeigt Dashboard mit Metrics an
```

### 3. **Formelsammlung Generierung**
```
User klickt "Formelsammlung generieren" (oder automatisch)
    ↓
Frontend: POST /api/generate-formulas {category: "Mathe"}
    ↓
Backend: FormulaCollectionGenerator sammelt alle #Formel=Mathe Blocks
    ↓
Backend: Dedupliziert Formeln
    ↓
Backend: Erstellt Formelsammlung_Mathe.md mit Backlinks
    ↓
Backend: WebSocket Event "formula_updated" an Frontend
    ↓
Frontend: Aktualisiert UI automatisch
```

### 4. **Task/Event Sync zu Google**
```
FileWatcher erkennt neue/geänderte Notiz
    ↓
Backend: Re-parst File, extrahiert Tasks/Events
    ↓
SyncManager prüft: Neu? Geändert? Gelöscht?
    ↓
Falls neu: GoogleTasksService.uploadTask()
    ↓
Google API Call mit OAuth Token
    ↓
Response: Google Task ID
    ↓
SyncManager speichert Mapping (local_id ↔ google_id) in SQLite
    ↓
WebSocket Event "task_synced" an Frontend
    ↓
Frontend: Zeigt Sync-Status "✓ Synced"
```

### 5. **Bi-Directional Sync (Task Completion)**
```
Scheduled Task (alle 5 Min):
SyncManager.syncAll()
    ↓
GoogleTasksService.fetchTasks() → Holt alle Google Tasks
    ↓
Vergleicht Status mit lokalen Tasks (via SQLite Mapping)
    ↓
Falls Google Task completed, aber lokal nicht:
    ↓
Backend: Öffnet .md File, ändert `- [ ]` zu `- [x]`
    ↓
FileWatcher triggert Re-Parse
    ↓
WebSocket Event "task_updated"
    ↓
Frontend: Updated Task-Liste
```

---

## 🔐 Sicherheit & Datenschutz

### Lokale Datenspeicherung
**Config & State:**
- **macOS:** `~/Library/Application Support/StudyCenter/`
- **Windows:** `%APPDATA%\StudyCenter\`

**Gespeicherte Daten:**
```
StudyCenter/
├── config.json          # Vault configs
├── google_tokens.json   # OAuth tokens (encrypted)
├── sync_state.db        # SQLite DB (sync mappings)
└── logs/
    └── app.log
```

### OAuth Token Management
- Tokens werden verschlüsselt gespeichert
- Auto-Refresh bei Ablauf
- User kann Verbindung trennen (Tokens werden gelöscht)

### Datenschutz
- **Keine Cloud-Speicherung:** Alle Notizen bleiben lokal
- **Google Sync Optional:** User kann deaktivieren
- **Keine Analytics:** Keine Telemetrie, keine Tracking

---

## 🧪 Testing-Strategie

### Unit Tests (C++ Backend)
- **Framework:** Google Test
- **Coverage:** Alle Parser, Extractors, Generators
- **CI/CD:** GitHub Actions (Build + Test on Windows & macOS)

### Integration Tests
- **Backend API Tests:** Postman / curl Scripts
- **Frontend Tests:** Jest + React Testing Library
- **E2E Tests:** Playwright (optional)

### Manual Testing Checklist
- [ ] Vault Scanning auf beiden Platforms
- [ ] Formelsammlung Generierung
- [ ] Task/Event Extraction
- [ ] Google Sync (beide Richtungen)
- [ ] File Watcher (neue Datei, Änderung, Löschen)
- [ ] UI Responsiveness
- [ ] Search Funktionalität
- [ ] Settings Persistierung

---

## 🚀 Deployment

### macOS
**Build:**
```bash
cd backend
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

cd ../frontend
npm run build:frontend
npm run package:mac
```

**Output:**
- `dist/StudyCenter.app`
- `dist/StudyCenter.dmg` (Installer)

**Installation:**
- User zieht .app in `/Applications`
- Erster Start: "Öffnen" bestätigen (Gatekeeper)

### Windows
**Build:**
```bash
cd backend
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release

cd ../frontend
npm run build:frontend
npm run package:win
```

**Output:**
- `dist/StudyCenter Setup.exe` (NSIS Installer)
- `dist/StudyCenter.exe` (Portable)

**Installation:**
- User führt Installer aus
- App wird in `C:\Program Files\StudyCenter` installiert
- Desktop Shortcut wird erstellt

---

## 📚 Dependencies

### C++ Backend
```cmake
# CMakeLists.txt
find_package(CURL REQUIRED)
find_package(SQLite3 REQUIRED)

# Header-only (included in repo)
# - nlohmann/json
# - cpp-httplib

# Submodule / External
# - efsw (File Watcher)
```

### Frontend (package.json)
```json
{
  "dependencies": {
    "electron": "^28.0.0",
    "react": "^18.2.0",
    "react-dom": "^18.2.0",
    "react-router-dom": "^6.20.0",
    "recharts": "^2.10.0",
    "tailwindcss": "^3.4.0"
  },
  "devDependencies": {
    "@types/react": "^18.2.0",
    "typescript": "^5.3.0",
    "webpack": "^5.89.0",
    "electron-builder": "^24.9.0"
  }
}
```

---

## 🔮 Zukünftige Features (Optional)

1. **Linux Support:** Kompiliert bereits, nur Packaging fehlt
2. **Cloud Backup:** Optional Vault-Backup zu Cloud-Dienst
3. **AI-Features:**
   - Auto-Zusammenfassungen mit Claude API
   - Smart Tagging
   - Formel-Erklärungen
4. **Mobile App:** iOS/Android Companion (React Native)
5. **Collaboration:** Shared Vaults mit anderen Usern
6. **Anki Integration:** Flashcards aus Formelsammlungen
7. **Custom Plugins:** Plugin-System für User Extensions
8. **Voice Dictation:** Spracheingabe für Notizen
9. **Handwriting Support:** Tablet-Support für handschriftliche Notizen
10. **Calendar Widgets:** macOS Widgets / Windows Live Tiles

---

## 🆘 Troubleshooting

### Backend startet nicht
**Symptom:** Frontend zeigt "Backend not reachable"  
**Lösung:**
- Check if Port 8765 ist frei: `lsof -i :8765` (macOS) / `netstat -ano | findstr :8765` (Windows)
- Backend manuell starten: `./backend/build/StudyCenterBackend` (Mac) oder `backend\build\Release\StudyCenterBackend.exe` (Win)
- Logs prüfen: `~/.studycenter/logs/app.log`

### File Watcher funktioniert nicht
**Symptom:** Änderungen werden nicht erkannt  
**Lösung:**
- Check File Permissions auf Vault-Ordner
- efsw Library korrekt gelinkt? `ldd StudyCenterBackend` (Linux/Mac) oder Dependency Walker (Win)
- Vault-Pfad korrekt in Settings?

### Google Sync schlägt fehl
**Symptom:** Tasks/Events werden nicht hochgeladen  
**Lösung:**
- OAuth Tokens abgelaufen? Re-Authenticate in Settings
- Internet-Verbindung vorhanden?
- Google API Quota erreicht? (unwahrscheinlich, aber möglich)
- Logs: `~/.studycenter/logs/app.log` → "Google API Error"

### App startet nicht nach Update
**macOS:**
- Gatekeeper: `xattr -d com.apple.quarantine /Applications/StudyCenter.app`

**Windows:**
- Antivirus blockiert? StudyCenter.exe als Ausnahme hinzufügen

---

## 📖 Weitere Ressourcen

- **Electron Docs:** https://www.electronjs.org/docs
- **CMake Tutorial:** https://cmake.org/cmake/help/latest/guide/tutorial/index.html
- **cpp-httplib:** https://github.com/yhirose/cpp-httplib
- **efsw:** https://github.com/SpartanJ/efsw
- **Google Calendar API:** https://developers.google.com/calendar/api
- **Google Tasks API:** https://developers.google.com/tasks

---

**Version:** 1.0.0  
**Last Updated:** 2025-01-10  
**Author:** Niklas (mit Claude)
