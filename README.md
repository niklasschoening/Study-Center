# Study-Center

Cross-Platform Desktop-Anwendung (Windows & macOS) für Obsidian-basiertes Studienmanagement.

## 📋 Übersicht

**Study-Center** ist ein intelligentes Studienmanagementsystem, das automatisch:
- 📐 Formelsammlungen aus Obsidian-Notizen generiert
- ✅ Tasks extrahiert und mit Google Tasks synchronisiert
- 📅 Termine erkennt und mit Google Calendar synchronisiert
- 📝 Zusammenfassungen konsolidiert
- 📊 Einen Überblick über alle Fächer/Module bietet

## 🏗️ Technologie-Stack

### Backend (C++)
- **C++17/20** - Core-Logik
- **CMake** - Build System
- **cpp-httplib** - HTTP Server
- **nlohmann/json** - JSON Parsing
- **libcurl** - Google API Integration
- **SQLite** - Sync State Management
- **efsw** - File Watching

### Frontend (Electron + React)
- **Electron** - Desktop Framework
- **React 18** - UI Framework
- **TypeScript** - Type Safety
- **Tailwind CSS** - Styling

## 🚀 Getting Started

### Voraussetzungen

**macOS:**
- Xcode Command Line Tools: `xcode-select --install`
- CMake: `brew install cmake`
- Node.js 18+: `brew install node`

**Windows:**
- Visual Studio 2022 (with C++ workload)
- CMake 3.20+
- Node.js 18+

### Installation

1. **Repository klonen:**
   ```bash
   git clone <repository-url>
   cd Study-Center_V2
   ```

2. **Backend kompilieren:**
   ```bash
   cd backend
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   cd ..
   ```

3. **Frontend Dependencies installieren:**
   ```bash
   cd frontend
   npm install
   cd ..
   ```

4. **App starten:**
   ```bash
   cd frontend
   npm run build
   npm start
   ```

## 📁 Projekt-Struktur

```
Study-Center_V2/
├── backend/                 # C++ Backend
│   ├── include/            # Header files
│   ├── src/                # Source files
│   ├── external/           # Third-party libraries
│   ├── tests/              # Unit tests
│   └── CMakeLists.txt      # CMake configuration
│
├── frontend/               # Electron + React Frontend
│   ├── src/
│   │   ├── main.ts         # Electron main process
│   │   ├── renderer.tsx    # React entry point
│   │   ├── components/     # React components
│   │   ├── services/       # API services
│   │   ├── models/         # TypeScript models
│   │   └── utils/          # Utility functions
│   ├── public/             # Static assets
│   ├── package.json
│   ├── tsconfig.json
│   └── webpack.config.js
│
├── shared/                 # Shared between backend & frontend
│   └── api-schema.json     # API contract
│
├── .claude/                # Claude Code documentation
│   ├── documentation.md    # Architecture docs
│   ├── dev-steps.md        # Development roadmap
│   ├── best-practices.md   # Coding guidelines
│   └── claude-code-prompt.md
│
└── README.md
```

## 🔧 Development

### Backend kompilieren (Development)
```bash
cd backend
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/bin/StudyCenterBackend
```

### Frontend Development Server
```bash
cd frontend
npm run dev    # Watch mode
npm start      # Start Electron
```

## 📝 Development Workflow

Wir folgen dem **Feature Branch Workflow**:

1. **Neues Feature starten:**
   ```bash
   git checkout main
   git pull origin main
   git checkout -b feature/<feature-name>
   ```

2. **Entwickeln und committen:**
   ```bash
   git add .
   git commit -m "feat(scope): description"
   ```

3. **Testen:**
   - Alle Tests müssen erfolgreich sein
   - Manuelle Tests auf beiden Plattformen

4. **Merge nach vollständigem Test:**
   ```bash
   git checkout main
   git merge feature/<feature-name>
   git push origin main
   ```

**Wichtig:** `main` Branch enthält NUR vollständig getesteten, funktionsfähigen Code!

## 🧪 Testing

### Backend Tests
```bash
cd backend/build
ctest
```

### Frontend Tests
```bash
cd frontend
npm test
```

## 📦 Packaging

### macOS
```bash
cd frontend
npm run package:mac
```
Output: `frontend/dist/StudyCenter.dmg`

### Windows
```bash
cd frontend
npm run package:win
```
Output: `frontend/dist/StudyCenter Setup.exe`

## 📚 Dokumentation

Vollständige Dokumentation im [`.claude/`](.claude/) Verzeichnis:
- [`documentation.md`](.claude/documentation.md) - Architektur & Design
- [`dev-steps.md`](.claude/dev-steps.md) - Schritt-für-Schritt Entwicklungsplan
- [`best-practices.md`](.claude/best-practices.md) - Coding Guidelines
- [`claude-code-prompt.md`](.claude/claude-code-prompt.md) - KI-Assistent Setup

## 🎯 Roadmap

### Phase 1: Foundation ✅ (aktuell)
- [x] Step 1: Project Structure Setup
- [ ] Step 2: C++ HTTP Server
- [ ] Step 3: Electron Frontend Setup
- [ ] Step 4: File Scanner
- [ ] Step 5: Vault Manager

### Phase 2: Parsing & Extraction
- [ ] Step 6: Markdown Parser
- [ ] Step 7: Tag-Based Content Extraction
- [ ] Step 8: Formula Collection Generator
- [ ] Step 9: Task Extraction
- [ ] Step 10: Event Extraction

### Phase 3: File Watching
- [ ] Step 11: File Watcher
- [ ] Step 12: WebSocket Communication
- [ ] Step 13: Summary Generator

### Phase 4: Google Integration
- [ ] Step 14: Google OAuth
- [ ] Step 15: Google Calendar Integration
- [ ] Step 16: Google Tasks Integration
- [ ] Step 17: Sync Manager

### Phase 5: UI/UX
- [ ] Step 18-22: Dashboard, Views, Search, Analytics

### Phase 6: Polish & Packaging
- [ ] Step 23-28: Settings, Export, Notifications, Packaging

## 👨‍💻 Author

Niklas - Duales Studium Embedded Systems, DHBW Stuttgart

## 📄 License

MIT License

---

**Status:** In Development - Step 1 Complete ✅
