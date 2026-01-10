# Study-Center - Development Steps

## 📋 Project Overview
Cross-Platform Desktop-App (Windows & macOS) mit C++ Backend und Electron/React Frontend für Obsidian-basiertes Studienmanagement.

**Tech Stack:**
- **Backend:** C++ (File I/O, Parsing, APIs) - Cross-Platform
- **Frontend:** Electron + React + TypeScript - Cross-Platform
- **Communication:** HTTP/WebSocket (Platform-agnostic)
- **Platforms:** macOS 11+, Windows 10+

---

## 🏗️ PHASE 1: Foundation & Project Setup (Steps 1-5)

### **Step 1: Project Structure Setup**
**Ziel:** Basis-Struktur für Hybrid-Architektur erstellen

**Aufgaben:**
- [ ] Root-Verzeichnis erstellen: `StudyCenter/`
- [ ] Backend-Struktur aufbauen:
  ```
  backend/
  ├── CMakeLists.txt
  ├── include/
  │   ├── file_scanner.h
  │   ├── markdown_parser.h
  │   ├── vault_manager.h
  │   └── ipc_server.h
  ├── src/
  │   ├── main.cpp
  │   ├── file_scanner.cpp
  │   ├── markdown_parser.cpp
  │   ├── vault_manager.cpp
  │   └── ipc_server.cpp
  └── external/  # Third-party libraries
      ├── json/  # nlohmann/json
      └── httplib/  # cpp-httplib
  ```
- [ ] Frontend-Struktur aufbauen:
  ```
  frontend/
  ├── package.json
  ├── tsconfig.json
  ├── webpack.config.js
  ├── public/
  │   └── index.html
  └── src/
      ├── main.ts         # Electron main process
      ├── renderer.tsx    # React entry point
      ├── components/
      ├── services/
      ├── models/
      └── utils/
  ```
- [ ] Shared API Definition:
  ```
  shared/
  └── api-schema.json  # IPC message definitions
  ```

**Deliverables:**
- CMakeLists.txt mit Dependencies
- package.json mit Electron + React + TypeScript
- Basis-README.md

**Testing:**
- CMake build funktioniert
- Electron App startet leeres Fenster

---

### **Step 2: C++ Backend - Basic HTTP Server**
**Ziel:** C++ Backend mit einfachem HTTP Server für IPC

**Aufgaben:**
- [ ] cpp-httplib integrieren
- [ ] Basic HTTP Server implementieren (Port 8765)
- [ ] `/health` Endpoint (GET) → `{"status": "ok"}`
- [ ] `/api/ping` Endpoint (GET) → `{"message": "pong"}`
- [ ] CORS Headers für Electron Frontend
- [ ] Logging-System (einfaches std::cout für jetzt)

**Code-Struktur:**
```cpp
// src/ipc_server.cpp
class IPCServer {
public:
    IPCServer(int port);
    void start();
    void registerRoute(const std::string& path, Handler handler);
private:
    httplib::Server server_;
};
```

**Deliverables:**
- `ipc_server.cpp` mit HTTP Server
- `main.cpp` startet Server auf Port 8765

**Testing:**
- `curl http://localhost:8765/health` gibt JSON zurück
- Server läuft stabil

---

### **Step 3: Electron Frontend - Basic Setup**
**Ziel:** Electron App mit React und IPC-Client

**Aufgaben:**
- [ ] Electron Main Process Setup
- [ ] React App mit TypeScript Bootstrap
- [ ] IPC Client Service erstellen
- [ ] Basic UI: Header + Sidebar + Content Area
- [ ] Backend-Connection testen

**Main Process (main.ts):**
```typescript
import { app, BrowserWindow } from 'electron';
import { spawn } from 'child_process';

let backendProcess;
let mainWindow;

app.on('ready', () => {
  // Start C++ Backend
  backendProcess = spawn('./backend/build/StudyCenterBackend');
  
  // Create Window
  mainWindow = new BrowserWindow({
    width: 1200,
    height: 800,
    webPreferences: {
      nodeIntegration: true,
      contextIsolation: false
    }
  });
  
  mainWindow.loadFile('public/index.html');
});

app.on('quit', () => {
  backendProcess.kill();
});
```

**IPC Client Service:**
```typescript
// src/services/BackendService.ts
class BackendService {
  private baseUrl = 'http://localhost:8765/api';
  
  async ping(): Promise<{message: string}> {
    const response = await fetch(`${this.baseUrl}/ping`);
    return response.json();
  }
}
```

**Deliverables:**
- Electron App startet
- C++ Backend wird automatisch gestartet
- UI kann Backend pingen

**Testing:**
- App startet ohne Fehler
- Console zeigt "pong" von Backend

---

### **Step 4: File Scanner - C++ Backend**
**Ziel:** Vault-Verzeichnis scannen und .md Files finden

**Aufgaben:**
- [ ] `FileScanner` Klasse implementieren
- [ ] Recursive Directory Traversal mit `<filesystem>`
- [ ] Filter für `.md` Files
- [ ] Metadata extrahieren (Pfad, Größe, Modified Date)
- [ ] JSON Output für Frontend
- [ ] `/api/scan-vault` Endpoint (POST) → `{"path": "/path/to/vault"}`

**Code-Struktur:**
```cpp
// include/file_scanner.h
struct FileMetadata {
    std::string path;
    std::string filename;
    size_t size;
    std::string modified_date;
    std::string module;  // Extracted from folder structure
};

class FileScanner {
public:
    std::vector<FileMetadata> scanVault(const std::string& vaultPath);
private:
    bool isMarkdownFile(const std::filesystem::path& path);
    std::string extractModule(const std::filesystem::path& path);
};
```

**Frontend Integration:**
```typescript
// src/services/BackendService.ts
async scanVault(path: string): Promise<FileMetadata[]> {
  const response = await fetch(`${this.baseUrl}/scan-vault`, {
    method: 'POST',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({path})
  });
  return response.json();
}
```

**Deliverables:**
- FileScanner funktioniert
- API Endpoint gibt alle .md Files zurück
- Frontend kann Scan triggern

**Testing:**
- Scan eines Test-Vaults mit 10+ Files
- JSON Response enthält alle Files

---

### **Step 5: Vault Manager & Multi-Vault Support**
**Ziel:** Mehrere Vaults verwalten und speichern

**Aufgaben:**
- [ ] `VaultManager` Klasse (C++ Backend)
- [ ] Vault-Config in JSON speichern (`~/.studycenter/vaults.json`)
- [ ] CRUD Endpoints:
  - `POST /api/vaults/add` → Vault hinzufügen
  - `GET /api/vaults/list` → Alle Vaults
  - `DELETE /api/vaults/remove/:id` → Vault entfernen
- [ ] Frontend: Vault-Settings View
- [ ] Vault-Switcher in Sidebar

**Config-Struktur:**
```json
{
  "vaults": [
    {
      "id": "uuid-1",
      "name": "Uni DHBW",
      "path": "/Users/niklas/Obsidian/Uni",
      "created": "2025-01-10T10:00:00Z"
    }
  ]
}
```

**Frontend Components:**
```typescript
// src/components/VaultSelector.tsx
const VaultSelector = () => {
  const [vaults, setVaults] = useState<Vault[]>([]);
  
  useEffect(() => {
    BackendService.listVaults().then(setVaults);
  }, []);
  
  return (
    <div className="sidebar">
      {vaults.map(vault => (
        <VaultItem key={vault.id} vault={vault} />
      ))}
      <AddVaultButton />
    </div>
  );
};
```

**Deliverables:**
- Vault-Management funktioniert
- Config wird persistiert
- UI zeigt alle Vaults

**Testing:**
- 2 Vaults hinzufügen
- Zwischen Vaults wechseln
- Vault entfernen funktioniert

---

## 🔧 PHASE 2: Markdown Parsing & Content Extraction (Steps 6-10)

### **Step 6: Basic Markdown Parser**
**Ziel:** .md Files parsen und Frontmatter extrahieren

**Aufgaben:**
- [ ] `MarkdownParser` Klasse
- [ ] YAML Frontmatter Parser (oder externe lib)
- [ ] Content-Body Extraktion
- [ ] Headings erkennen (# ## ###)
- [ ] Links extrahieren `[[link]]`
- [ ] `/api/parse-file` Endpoint

**Code-Struktur:**
```cpp
struct MarkdownDocument {
    std::map<std::string, std::string> frontmatter;
    std::string body;
    std::vector<std::string> headings;
    std::vector<std::string> links;
};

class MarkdownParser {
public:
    MarkdownDocument parse(const std::string& filePath);
private:
    std::map<std::string, std::string> parseFrontmatter(const std::string& text);
    std::string extractBody(const std::string& text);
};
```

**Deliverables:**
- Parser funktioniert für Test-Files
- API gibt strukturierte Daten zurück

**Testing:**
- Test-File mit Frontmatter + Body parsen
- Alle Headings werden erkannt

---

### **Step 7: Tag-Based Content Extraction**
**Ziel:** `#Formel=Mathe ... ----` Blöcke erkennen

**Aufgaben:**
- [ ] `ContentBlockExtractor` Klasse
- [ ] Regex für `#<Type>=<Category> ... ----` Pattern
- [ ] Unterstützte Types:
  - `#Formel=<Fach>`
  - `#Task=<Fach>`
  - `#Termin=<Fach>`
  - `#Zusammenfassung=<Fach>`
- [ ] Content zwischen Tag und `----` extrahieren
- [ ] Source-Notiz verlinken

**Data Structure:**
```cpp
enum class BlockType { FORMULA, TASK, EVENT, SUMMARY };

struct ContentBlock {
    BlockType type;
    std::string category;  // z.B. "Mathe"
    std::string content;
    std::string sourceFile;
    int lineNumber;
};

class ContentBlockExtractor {
public:
    std::vector<ContentBlock> extract(const MarkdownDocument& doc, 
                                      const std::string& sourceFile);
};
```

**API Endpoint:**
```
POST /api/extract-blocks
Body: {"filePath": "/path/to/note.md"}
Response: [
  {
    "type": "FORMULA",
    "category": "Mathe",
    "content": "E = mc²\nEnergie...",
    "sourceFile": "Mathe/Relativitätstheorie.md",
    "lineNumber": 42
  }
]
```

**Deliverables:**
- Extractor erkennt alle Tag-Types
- API gibt strukturierte Blocks zurück

**Testing:**
- Test-File mit 3 verschiedenen Block-Types
- Alle werden korrekt extrahiert

---

### **Step 8: Formula Collection Generator**
**Ziel:** Automatische Formelsammlungen generieren

**Aufgaben:**
- [ ] `FormulaCollectionGenerator` Klasse
- [ ] Sammelt alle Formel-Blocks pro Fach
- [ ] Generiert `Formelsammlung_<Fach>.md`
- [ ] Mit Backlinks zur Original-Notiz (Obsidian-Link)
- [ ] Deduplizierung (gleiche Formel nur einmal)
- [ ] Auto-Update bei File-Änderungen
- [ ] `/api/generate-formulas` Endpoint

**Generated File Format:**
```markdown
# Formelsammlung Mathe

## Relativitätstheorie
E = mc²
Energie gleich Masse mal Lichtgeschwindigkeit zum Quadrat

*Quelle: [[Mathe/Relativitätstheorie]]*

---

## Trigonometrie
sin²(x) + cos²(x) = 1

*Quelle: [[Mathe/Grundlagen]]*
```

**Code-Struktur:**
```cpp
class FormulaCollectionGenerator {
public:
    void generate(const std::string& vaultPath, 
                  const std::string& category);
private:
    std::vector<ContentBlock> collectFormulas(const std::string& category);
    void writeCollection(const std::string& outputPath, 
                        const std::vector<ContentBlock>& formulas);
    std::string createObsidianLink(const std::string& filePath);
};
```

**Deliverables:**
- Generator erstellt korrekte .md Files
- Backlinks funktionieren in Obsidian
- Deduplizierung funktioniert

**Testing:**
- 3 Notizen mit Formeln → 1 Formelsammlung
- Links in Obsidian öffnen die Original-Notiz

---

### **Step 9: Task Extraction & Model**
**Ziel:** Tasks aus Notizen extrahieren

**Aufgaben:**
- [ ] `TaskExtractor` Klasse
- [ ] Parst `#Task=<Fach>` Blocks
- [ ] Erkennt:
  - Task-Titel (erste Zeile)
  - Due Date (optional, Format: `@2025-01-15`)
  - Status (TODO/DONE, checkbox-Style `- [ ]` / `- [x]`)
- [ ] Task-Model erstellen
- [ ] `/api/extract-tasks` Endpoint
- [ ] Frontend: Task-List View

**Task Model:**
```cpp
struct Task {
    std::string id;  // UUID
    std::string title;
    std::string description;
    std::string category;  // Fach
    std::string dueDate;   // ISO format oder empty
    bool completed;
    std::string sourceFile;
};
```

**Parsing Example:**
```markdown
#Task=Mathe
- [ ] Übungsblatt 3 lösen @2025-01-12
Aufgaben 1-5 durcharbeiten
----
```
→ Task: title="Übungsblatt 3 lösen", due="2025-01-12", completed=false

**Frontend Component:**
```typescript
// src/components/TaskList.tsx
const TaskList = () => {
  const [tasks, setTasks] = useState<Task[]>([]);
  
  return (
    <div className="task-list">
      <h2>Offene Aufgaben</h2>
      {tasks.filter(t => !t.completed).map(task => (
        <TaskItem key={task.id} task={task} />
      ))}
      
      <h2>Erledigt</h2>
      {tasks.filter(t => t.completed).map(task => (
        <TaskItem key={task.id} task={task} />
      ))}
    </div>
  );
};
```

**Deliverables:**
- Tasks werden korrekt extrahiert
- Frontend zeigt Tasks an (TODO/DONE getrennt)

**Testing:**
- 5 Tasks in Notizen
- Frontend zeigt alle Tasks
- Filter nach Fach funktioniert

---

### **Step 10: Event/Termin Extraction**
**Ziel:** Termine aus Notizen extrahieren

**Aufgaben:**
- [ ] `EventExtractor` Klasse
- [ ] Parst `#Termin=<Fach>` Blocks
- [ ] Erkennt:
  - Event-Titel
  - Datum/Zeit (Format: `2025-01-15 14:00`)
  - Dauer (optional: `+2h` oder `14:00-16:00`)
- [ ] Event-Model erstellen
- [ ] `/api/extract-events` Endpoint
- [ ] Frontend: Calendar View (Timeline/Liste)

**Event Model:**
```cpp
struct Event {
    std::string id;
    std::string title;
    std::string category;  // Fach
    std::string startTime; // ISO 8601
    int durationMinutes;
    std::string sourceFile;
};
```

**Parsing Example:**
```markdown
#Termin=Mathe
Klausur Lineare Algebra
2025-01-20 10:00 +2h
Raum A301
----
```
→ Event: title="Klausur Lineare Algebra", start="2025-01-20T10:00:00", duration=120

**Frontend Component:**
```typescript
// src/components/EventTimeline.tsx
const EventTimeline = () => {
  const [events, setEvents] = useState<Event[]>([]);
  
  const sortedEvents = events
    .sort((a, b) => new Date(a.startTime) - new Date(b.startTime));
  
  return (
    <div className="timeline">
      {sortedEvents.map(event => (
        <EventCard key={event.id} event={event} />
      ))}
    </div>
  );
};
```

**Deliverables:**
- Events werden extrahiert
- Frontend zeigt Timeline
- Sortierung nach Datum

**Testing:**
- 3 Termine in verschiedenen Notizen
- Timeline zeigt chronologische Reihenfolge

---

## 🔄 PHASE 3: File Watching & Auto-Update (Steps 11-13)

### **Step 11: File Watcher - C++ Backend (Cross-Platform)**
**Ziel:** Automatisch auf Dateiänderungen reagieren (Windows & macOS)

**Aufgaben:**
- [ ] `efsw` Library integrieren (Cross-Platform File Watcher)
  - GitHub: https://github.com/SpartanJ/efsw
  - Support: Windows, macOS, Linux
- [ ] `FileWatcher` Klasse implementieren
- [ ] Watch Vault-Verzeichnis rekursiv
- [ ] Events:
  - File Created → Scan neue Datei
  - File Modified → Re-parse & Update Collections
  - File Deleted → Remove from Collections
- [ ] Debouncing (nicht sofort bei jedem Keystroke)
- [ ] WebSocket zu Frontend für Live-Updates
- [ ] Platform-Testing auf Windows UND macOS

**Code-Struktur:**
```cpp
class FileWatcher {
public:
    FileWatcher(const std::string& vaultPath);
    void start();
    void onFileChanged(std::function<void(const std::string&)> callback);
    void onFileCreated(std::function<void(const std::string&)> callback);
    void onFileDeleted(std::function<void(const std::string&)> callback);
private:
    void handleEvent(const FileEvent& event);
};
```

**Deliverables:**
- Watcher erkennt Änderungen
- Backend re-generiert Formelsammlungen automatisch

**Testing:**
- Notiz in Obsidian ändern
- Formelsammlung wird aktualisiert (ohne UI-Refresh nötig)

---

### **Step 12: WebSocket Communication**
**Ziel:** Live-Updates vom Backend zum Frontend

**Aufgaben:**
- [ ] WebSocket Server in C++ Backend (z.B. `websocketpp`)
- [ ] WebSocket Client im Frontend
- [ ] Events:
  - `vault_changed`: Neue Files / Änderungen
  - `formula_updated`: Formelsammlung neu generiert
  - `task_changed`: Task-Status geändert
- [ ] Frontend auto-refresh bei Events

**Backend:**
```cpp
class WebSocketServer {
public:
    void start(int port = 8766);
    void broadcast(const std::string& event, const nlohmann::json& data);
};

// Usage
wsServer.broadcast("formula_updated", {
    {"category", "Mathe"},
    {"file", "Formelsammlung_Mathe.md"}
});
```

**Frontend:**
```typescript
// src/services/WebSocketService.ts
class WebSocketService {
  private ws: WebSocket;
  
  connect() {
    this.ws = new WebSocket('ws://localhost:8766');
    
    this.ws.onmessage = (event) => {
      const {type, data} = JSON.parse(event.data);
      
      switch(type) {
        case 'formula_updated':
          this.handleFormulaUpdate(data);
          break;
        case 'task_changed':
          this.handleTaskChange(data);
          break;
      }
    };
  }
}
```

**Deliverables:**
- WebSocket Verbindung funktioniert
- Frontend reagiert auf Backend-Events

**Testing:**
- Notiz ändern → Frontend updated automatisch ohne Refresh

---

### **Step 13: Summary Generator**
**Ziel:** Zusammenfassungen pro Fach erstellen

**Aufgaben:**
- [ ] `SummaryGenerator` Klasse
- [ ] Parst `#Zusammenfassung=<Fach>` Blocks
- [ ] Sammelt alle Summaries pro Fach
- [ ] Generiert `Zusammenfassung_<Fach>.md`
- [ ] Chronologische Sortierung (neueste zuerst)
- [ ] Mit Source-Links

**Generated File Format:**
```markdown
# Zusammenfassung Mathe

## 2025-01-10 - Komplexe Zahlen
Eine komplexe Zahl z = a + bi besteht aus Realteil a und Imaginärteil b.
Betrag: |z| = √(a² + b²)

*Quelle: [[Mathe/Komplexe_Zahlen_Grundlagen]]*

---

## 2025-01-08 - Vektorräume
Ein Vektorraum über einem Körper K ist...

*Quelle: [[Mathe/Lineare_Algebra_Basics]]*
```

**Deliverables:**
- Summary-Generator funktioniert
- Frontend zeigt Zusammenfassungen an

**Testing:**
- 3 Summary-Blocks in verschiedenen Notizen
- Generierte Zusammenfassung ist korrekt sortiert

---

## 🌐 PHASE 4: Google API Integration (Steps 14-17)

### **Step 14: Google OAuth Setup**
**Ziel:** Google Account Authentication

**Aufgaben:**
- [ ] Google Cloud Project erstellen
- [ ] OAuth 2.0 Credentials (Desktop App)
- [ ] Scopes aktivieren:
  - `https://www.googleapis.com/auth/calendar`
  - `https://www.googleapis.com/auth/tasks`
- [ ] OAuth Flow im Frontend (electron-oauth-service)
- [ ] Token speichern (`~/.studycenter/google_tokens.json`)
- [ ] Token Refresh implementieren

**Frontend OAuth Flow:**
```typescript
// src/services/GoogleAuthService.ts
class GoogleAuthService {
  private readonly clientId = 'YOUR_CLIENT_ID';
  
  async authenticate(): Promise<string> {
    // Open Google OAuth in external browser
    const authUrl = this.buildAuthUrl();
    shell.openExternal(authUrl);
    
    // Listen for redirect with code
    const code = await this.listenForAuthCode();
    
    // Exchange code for tokens
    const tokens = await this.exchangeCode(code);
    
    // Save tokens
    await this.saveTokens(tokens);
    
    return tokens.access_token;
  }
}
```

**Deliverables:**
- OAuth Flow funktioniert
- Tokens werden persistiert
- Auto-Refresh bei Ablauf

**Testing:**
- Login mit Google Account
- Token nach Neustart noch gültig

---

### **Step 15: Google Calendar Integration - C++ Backend**
**Ziel:** Events zu Google Calendar syncen

**Aufgaben:**
- [ ] Google Calendar API in C++ (libcurl für HTTP)
- [ ] `GoogleCalendarService` Klasse
- [ ] Upload Events:
  - POST zu `https://www.googleapis.com/calendar/v3/calendars/primary/events`
  - Mit OAuth Token
- [ ] Duplikat-Erkennung (gleicher Titel + Datum)
- [ ] Bi-direktionaler Sync (später):
  - GET Events aus Google
  - Vergleich mit lokalen Events
  - Konflikte erkennen

**Code-Struktur:**
```cpp
class GoogleCalendarService {
public:
    GoogleCalendarService(const std::string& accessToken);
    
    bool uploadEvent(const Event& event);
    std::vector<Event> fetchEvents(const std::string& startDate, 
                                    const std::string& endDate);
    bool deleteEvent(const std::string& eventId);
    
private:
    std::string makeApiCall(const std::string& endpoint, 
                           const std::string& method,
                           const nlohmann::json& body);
    std::string accessToken_;
};
```

**API Request Example:**
```json
POST /calendar/v3/calendars/primary/events
{
  "summary": "Klausur Lineare Algebra",
  "start": {
    "dateTime": "2025-01-20T10:00:00",
    "timeZone": "Europe/Berlin"
  },
  "end": {
    "dateTime": "2025-01-20T12:00:00",
    "timeZone": "Europe/Berlin"
  },
  "description": "Quelle: Mathe/Semester1/Klausurvorbereitung.md"
}
```

**Deliverables:**
- Events werden zu Google hochgeladen
- Duplikate werden vermieden
- Source-Link in Description

**Testing:**
- 3 Events syncen
- In Google Calendar sichtbar
- Keine Duplikate bei erneutem Sync

---

### **Step 16: Google Tasks Integration - C++ Backend**
**Ziel:** Tasks zu Google Tasks syncen

**Aufgaben:**
- [ ] `GoogleTasksService` Klasse
- [ ] Upload Tasks:
  - POST zu `https://tasks.googleapis.com/tasks/v1/lists/@default/tasks`
- [ ] Due Date mapping
- [ ] Status Sync (completed = true/false)
- [ ] Bi-direktionaler Sync:
  - In Google erledigte Tasks → zurück nach Obsidian
  - Checkbox in .md File aktualisieren

**Code-Struktur:**
```cpp
class GoogleTasksService {
public:
    GoogleTasksService(const std::string& accessToken);
    
    bool uploadTask(const Task& task);
    std::vector<Task> fetchTasks(const std::string& listId = "@default");
    bool updateTaskStatus(const std::string& taskId, bool completed);
    
private:
    std::string accessToken_;
};
```

**API Request:**
```json
POST /tasks/v1/lists/@default/tasks
{
  "title": "Übungsblatt 3 lösen",
  "notes": "Aufgaben 1-5\nQuelle: Mathe/Übungen.md",
  "due": "2025-01-12T00:00:00.000Z",
  "status": "needsAction"
}
```

**Bi-directional Sync Logic:**
1. Backend fetched Google Tasks regelmäßig (alle 5 Min)
2. Vergleicht mit lokalen Tasks (via ID mapping in DB)
3. Wenn Google Task completed → Update .md File:
   ```markdown
   #Task=Mathe
   - [x] Übungsblatt 3 lösen @2025-01-12  # Auto-updated
   ```

**Deliverables:**
- Tasks werden hochgeladen
- Status-Sync funktioniert beide Richtungen
- .md Files werden automatisch aktualisiert

**Testing:**
- Task in Obsidian erstellen → In Google Tasks sichtbar
- In Google Tasks abhaken → In Obsidian aktualisiert

---

### **Step 17: Sync Manager & State Tracking**
**Ziel:** Duplikate vermeiden und Sync-State verwalten

**Aufgaben:**
- [ ] `SyncManager` Klasse
- [ ] Lokale Datenbank für Sync-State (SQLite)
- [ ] Tables:
  - `synced_events`: (local_id, google_id, last_synced)
  - `synced_tasks`: (local_id, google_id, last_synced)
- [ ] Sync-Logik:
  - Neue Items → Upload
  - Geänderte Items → Update
  - Gelöschte Items → Delete
- [ ] Konflikterkennung (lokal + remote geändert)
- [ ] UI: Sync-Status anzeigen ("Syncing...", "✓ Synced")

**Code-Struktur:**
```cpp
class SyncManager {
public:
    void syncAll();
    void syncEvents();
    void syncTasks();
    
    SyncStatus getStatus();
    
private:
    void uploadNewItems();
    void updateModifiedItems();
    void deleteRemovedItems();
    void resolveConflicts();
    
    SQLite::Database db_;
    GoogleCalendarService* calendarService_;
    GoogleTasksService* tasksService_;
};
```

**Frontend Status Display:**
```typescript
const SyncStatus = () => {
  const [status, setStatus] = useState<'idle' | 'syncing' | 'error'>('idle');
  
  return (
    <div className="sync-status">
      {status === 'syncing' && <Spinner />}
      {status === 'idle' && <CheckIcon />}
      {status === 'error' && <ErrorIcon />}
    </div>
  );
};
```

**Deliverables:**
- Sync-State wird persistiert
- Keine Duplikate mehr
- Konflikte werden angezeigt (User entscheidet)

**Testing:**
- 10 Tasks/Events syncen
- App neustarten → Kein erneuter Upload
- Task in Google ändern → Konflikt wird erkannt

---

## 🎨 PHASE 5: UI/UX & Dashboard (Steps 18-22)

### **Step 18: Dashboard - Fächer-Übersicht**
**Ziel:** Startseite mit allen Fächern und Key-Metrics

**Aufgaben:**
- [ ] Dashboard Component
- [ ] Fächer-Kacheln mit:
  - Fach-Name
  - Anzahl Notizen
  - Offene Tasks
  - Nächster Termin
  - Last Updated
- [ ] Click → Fach-Detailansicht
- [ ] Quick Actions:
  - "Neuer Aufschrieb"
  - "Formelsammlung öffnen"

**Component Structure:**
```typescript
// src/components/Dashboard.tsx
const Dashboard = () => {
  const [modules, setModules] = useState<Module[]>([]);
  
  return (
    <div className="dashboard">
      <Header />
      
      <div className="module-grid">
        {modules.map(module => (
          <ModuleCard 
            key={module.name}
            name={module.name}
            noteCount={module.noteCount}
            openTasks={module.openTaskCount}
            nextEvent={module.nextEvent}
            onClick={() => navigate(`/module/${module.name}`)}
          />
        ))}
      </div>
      
      <QuickActions />
    </div>
  );
};
```

**ModuleCard Design:**
```
┌─────────────────────────┐
│ 📐 Mathe               │
├─────────────────────────┤
│ 23 Notizen             │
│ 5 offene Aufgaben      │
│ Nächste Klausur: 20.01 │
│                         │
│ [Formelsammlung öffnen] │
└─────────────────────────┘
```

**Deliverables:**
- Dashboard zeigt alle Fächer
- Metrics werden korrekt berechnet
- Navigation funktioniert

**Testing:**
- 3 Fächer mit unterschiedlichen Stats
- Click führt zur Detailansicht

---

### **Step 19: Fach-Detailansicht**
**Ziel:** Alle Inhalte eines Fachs anzeigen

**Aufgaben:**
- [ ] Module Detail Component
- [ ] Tabs:
  - "Notizen" → Liste aller .md Files
  - "Formelsammlung" → Rendered Markdown
  - "Aufgaben" → Task-Liste
  - "Termine" → Event-Timeline
  - "Zusammenfassung" → Rendered Markdown
- [ ] Filter & Sort für Notizen
- [ ] "In Obsidian öffnen" Button

**Component:**
```typescript
const ModuleDetail = ({moduleName}: {moduleName: string}) => {
  const [activeTab, setActiveTab] = useState<'notes' | 'formulas' | 'tasks' | 'events'>('notes');
  
  return (
    <div className="module-detail">
      <Header title={moduleName} />
      
      <Tabs active={activeTab} onChange={setActiveTab}>
        <Tab id="notes">Notizen</Tab>
        <Tab id="formulas">Formelsammlung</Tab>
        <Tab id="tasks">Aufgaben</Tab>
        <Tab id="events">Termine</Tab>
      </Tabs>
      
      <TabContent>
        {activeTab === 'notes' && <NotesList module={moduleName} />}
        {activeTab === 'formulas' && <FormulasView module={moduleName} />}
        {activeTab === 'tasks' && <TasksView module={moduleName} />}
        {activeTab === 'events' && <EventsView module={moduleName} />}
      </TabContent>
    </div>
  );
};
```

**Deliverables:**
- Detailansicht zeigt alle Daten
- Tabs funktionieren
- Markdown wird korrekt gerendert

**Testing:**
- Navigation zu Mathe-Modul
- Alle Tabs zeigen korrekte Daten
- Formelsammlung wird schön gerendert

---

### **Step 20: "Neuer Aufschrieb" Dialog**
**Ziel:** Quick-Create für neue Notizen

**Aufgaben:**
- [ ] Dialog beim App-Start (optional, in Settings togglebar)
- [ ] "Neuer Aufschrieb?" [Ja] [Nein]
- [ ] Falls Ja:
  - Fach-Auswahl (Dropdown)
  - Titel eingeben
  - Template-Auswahl (optional)
  - [Erstellen] → Backend erstellt .md File, öffnet Obsidian
- [ ] Backend Endpoint: `POST /api/create-note`

**Dialog Design:**
```
╔═══════════════════════════╗
║ Neuer Aufschrieb          ║
╠═══════════════════════════╣
║ Fach: [Mathe ▼]          ║
║                           ║
║ Titel: [____________]     ║
║                           ║
║ Template: [Standard ▼]    ║
║                           ║
║ [Abbrechen]   [Erstellen] ║
╚═══════════════════════════╝
```

**Backend:**
```cpp
// POST /api/create-note
// Body: {module, title, template}
// Returns: {path, created}

void createNote(const std::string& vaultPath,
                const std::string& module,
                const std::string& title,
                const std::string& templateName) {
    std::string filePath = vaultPath + "/" + module + "/" + title + ".md";
    std::string content = loadTemplate(templateName);
    
    // Replace placeholders
    content = replace(content, "{{title}}", title);
    content = replace(content, "{{date}}", getCurrentDate());
    
    writeFile(filePath, content);
    
    // Open in Obsidian
    openInObsidian(filePath);
}
```

**Deliverables:**
- Dialog funktioniert
- Notiz wird erstellt
- Obsidian öffnet die neue Notiz

**Testing:**
- Neue Notiz "Komplexe Zahlen" in Mathe erstellen
- Obsidian öffnet automatisch
- File erscheint im Dashboard

---

### **Step 21: Search & Filter System**
**Ziel:** Globale Suche über alle Notizen

**Aufgaben:**
- [ ] Search Bar in Header
- [ ] Backend: Full-Text Search
  - `/api/search?q=<query>`
  - Durchsucht Titel + Content + Tags
- [ ] Frontend: Search Results View
- [ ] Filter-Optionen:
  - Nach Fach
  - Nach Datum
  - Nach Type (Notiz, Formel, Task, Event)
- [ ] Sortierung (Relevanz, Datum, Titel)
- [ ] Keyboard Shortcut: `Cmd+F`

**Search Index (optional):**
```cpp
// Simple inverted index for faster search
class SearchIndex {
public:
    void indexFile(const std::string& filePath, const MarkdownDocument& doc);
    std::vector<SearchResult> search(const std::string& query);
private:
    std::map<std::string, std::vector<std::string>> invertedIndex_;
};
```

**Frontend:**
```typescript
const SearchBar = () => {
  const [query, setQuery] = useState('');
  const [results, setResults] = useState<SearchResult[]>([]);
  
  const handleSearch = async (q: string) => {
    const res = await BackendService.search(q);
    setResults(res);
  };
  
  return (
    <div className="search">
      <input 
        type="text"
        placeholder="Suche... (Cmd+F)"
        value={query}
        onChange={(e) => {
          setQuery(e.target.value);
          handleSearch(e.target.value);
        }}
      />
      
      {results.length > 0 && (
        <SearchResults results={results} />
      )}
    </div>
  );
};
```

**Deliverables:**
- Suche funktioniert über alle Files
- Results werden sortiert
- Click öffnet Notiz

**Testing:**
- Suche nach "Komplexe Zahlen"
- Findet alle relevanten Notizen
- Filter nach Fach funktioniert

---

### **Step 22: Statistics & Analytics Dashboard**
**Ziel:** Lern-Übersicht und Progress-Tracking

**Aufgaben:**
- [ ] Analytics View
- [ ] Charts/Statistiken:
  - Notizen pro Fach (Bar Chart)
  - Tasks: Completion Rate (Donut Chart)
  - Zeitstrahl: Notizen über Zeit (Line Chart)
  - Häufigste Tags/Keywords
- [ ] Backend: `/api/analytics` Endpoint
- [ ] Chart Library: Chart.js oder Recharts

**Analytics Data:**
```json
{
  "notesByModule": {
    "Mathe": 23,
    "Physik": 15,
    "Programmieren": 18
  },
  "taskCompletionRate": 0.73,
  "notesOverTime": [
    {"date": "2025-01-01", "count": 5},
    {"date": "2025-01-02", "count": 3}
  ],
  "topTags": ["Lineare Algebra", "Komplexe Zahlen", "Arrays"]
}
```

**Frontend:**
```typescript
import { BarChart, Bar, XAxis, YAxis } from 'recharts';

const Analytics = () => {
  const [data, setData] = useState<AnalyticsData>();
  
  return (
    <div className="analytics">
      <h2>Statistiken</h2>
      
      <div className="chart-grid">
        <div className="chart">
          <h3>Notizen pro Fach</h3>
          <BarChart data={data.notesByModule}>
            <Bar dataKey="count" fill="#8884d8" />
            <XAxis dataKey="module" />
            <YAxis />
          </BarChart>
        </div>
        
        <div className="chart">
          <h3>Task Completion</h3>
          <DonutChart value={data.taskCompletionRate} />
        </div>
      </div>
    </div>
  );
};
```

**Deliverables:**
- Analytics View zeigt Charts
- Daten werden korrekt berechnet
- Charts sind interaktiv

**Testing:**
- Analytics öffnen
- Charts zeigen korrekte Daten
- Hover zeigt Details

---

## 🚀 PHASE 6: Advanced Features & Polish (Steps 23-27)

### **Step 23: Settings & Configuration UI**
**Ziel:** User-Settings für Vaults, Sync, Templates

**Aufgaben:**
- [ ] Settings View
- [ ] Tabs:
  - "Vaults" → Vault Management
  - "Google" → OAuth Status, Disconnect
  - "Templates" → Template Editor
  - "Appearance" → Theme (Light/Dark)
  - "About" → Version, Credits
- [ ] Backend: Config File Management

**Settings Structure:**
```typescript
const Settings = () => {
  return (
    <div className="settings">
      <Sidebar>
        <MenuItem>Vaults</MenuItem>
        <MenuItem>Google Integration</MenuItem>
        <MenuItem>Templates</MenuItem>
        <MenuItem>Appearance</MenuItem>
        <MenuItem>About</MenuItem>
      </Sidebar>
      
      <Content>
        {activeTab === 'vaults' && <VaultSettings />}
        {activeTab === 'google' && <GoogleSettings />}
        {/* ... */}
      </Content>
    </div>
  );
};
```

**Deliverables:**
- Settings sind accessible
- Änderungen werden persistiert
- UI ist intuitiv

---

### **Step 24: Export & Backup System**
**Ziel:** Formelsammlungen/Zusammenfassungen exportieren

**Aufgaben:**
- [ ] Export-Funktionen:
  - Formelsammlung → PDF
  - Zusammenfassung → PDF
  - Alle Notizen eines Fachs → ZIP
- [ ] PDF Generation in C++ (z.B. libharu oder wkhtmltopdf)
- [ ] Backup-Funktion:
  - Vault → ZIP Archiv
  - Auto-Backup (täglich, optional)
- [ ] UI: Export-Buttons in Detailansicht

**Backend:**
```cpp
class ExportService {
public:
    std::string exportToPDF(const std::string& markdownFile);
    std::string createBackup(const std::string& vaultPath);
};
```

**Deliverables:**
- PDF Export funktioniert
- Backup erstellt ZIP
- Downloads landen im Downloads-Folder

**Testing:**
- Formelsammlung als PDF exportieren
- PDF enthält alle Formeln korrekt formatiert

---

### **Step 25: Notification System**
**Ziel:** Erinnerungen für Deadlines

**Aufgaben:**
- [ ] macOS Notification API nutzen
- [ ] Notification Service in Backend
- [ ] Checks:
  - Tasks mit Due Date heute/morgen
  - Events in nächsten 24h
- [ ] UI: Notification Preferences (On/Off, Timing)
- [ ] Badge auf App Icon (Anzahl offene Tasks)

**Electron Notifications:**
```typescript
import { Notification } from 'electron';

const showNotification = (title: string, body: string) => {
  new Notification({
    title,
    body,
    silent: false
  }).show();
};

// Example
showNotification(
  "Aufgabe fällig",
  "Übungsblatt 3 lösen ist heute fällig!"
);
```

**Deliverables:**
- Notifications erscheinen
- Badge zeigt Task-Count
- User kann Notifications deaktivieren

---

### **Step 26: Keyboard Shortcuts**
**Ziel:** Effiziente Navigation per Tastatur

**Aufgaben:**
- [ ] Shortcut System implementieren
- [ ] Global Shortcuts:
  - `Cmd+N`: Neuer Aufschrieb
  - `Cmd+F`: Suche
  - `Cmd+,`: Settings
  - `Cmd+1/2/3`: Switch Tabs
  - `Cmd+O`: Quick Switcher (Notizen/Fächer)
- [ ] UI: Shortcut-Hints anzeigen
- [ ] Settings: Shortcuts customizen

**Frontend:**
```typescript
import { useHotkeys } from 'react-hotkeys-hook';

const App = () => {
  useHotkeys('cmd+n', () => openNewNoteDialog());
  useHotkeys('cmd+f', () => focusSearchBar());
  useHotkeys('cmd+o', () => openQuickSwitcher());
  
  // ...
};
```

**Deliverables:**
- Shortcuts funktionieren
- UI zeigt Hints (z.B. Button: "Suche (Cmd+F)")
- Customization möglich

---

### **Step 27: Obsidian Embedded View (Optional/Final)**
**Ziel:** Obsidian läuft "in" der App

**Aufgaben:**
- [ ] WebView Container für Obsidian
- [ ] Obsidian als iframe einbetten (falls möglich)
- [ ] Custom CSS Injection für einheitliches Look
- [ ] Kommunikation zwischen App und Obsidian
- [ ] Fallback: Weiterhin extern öffnen

**Hinweis:** Obsidian ist eine Electron-App selbst, embedding ist möglicherweise nicht trivial. Alternative:
- Obsidian per Applescript/CLI steuern
- Deep-Linking über `obsidian://` URLs

**Deliverables:**
- Obsidian öffnet innerhalb der App (oder seamless external)
- Workflow fühlt sich integriert an

---

## 📦 FINAL PHASE: Packaging & Distribution (Step 28)

### **Step 28: App Packaging & Distribution (Windows & macOS)**
**Ziel:** Installierbare Apps für beide Platforms

**Aufgaben:**
- [ ] Electron Builder Setup für Multi-Platform
- [ ] App Icons erstellen:
  - macOS: .icns
  - Windows: .ico
- [ ] Build Scripts:
  - `npm run build`: Frontend kompilieren
  - `cmake --build backend`: C++ Backend kompilieren (beide Platforms)
  - `npm run package:mac`: macOS .app + DMG
  - `npm run package:win`: Windows .exe + Installer
- [ ] Platform-spezifische Configs
- [ ] Code Signing (optional)
- [ ] Auto-Updater (beide Platforms)

**Build Pipeline:**
```json
// package.json
{
  "scripts": {
    "build:backend:mac": "cd backend && cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build",
    "build:backend:win": "cd backend && cmake -B build -G \"Visual Studio 17 2022\" && cmake --build build --config Release",
    "build:frontend": "webpack --mode production",
    "package:mac": "npm run build:backend:mac && npm run build:frontend && electron-builder --mac",
    "package:win": "npm run build:backend:win && npm run build:frontend && electron-builder --win"
  },
  "build": {
    "appId": "com.niklas.studycenter",
    "productName": "Study-Center",
    "mac": {
      "category": "public.app-category.education",
      "target": ["dmg", "zip"],
      "icon": "build/icon.icns"
    },
    "win": {
      "target": ["nsis", "portable"],
      "icon": "build/icon.ico"
    },
    "files": [
      "dist/**/*",
      "backend/build/Release/StudyCenterBackend.exe",
      "backend/build/StudyCenterBackend"
    ]
  }
}
```

**Platform-spezifische Backend Binary:**
```typescript
// main.ts
const isWindows = process.platform === 'win32';
const backendBinary = isWindows 
  ? './backend/build/Release/StudyCenterBackend.exe'
  : './backend/build/StudyCenterBackend';

backendProcess = spawn(backendBinary);
```

**Deliverables:**
- macOS: `StudyCenter.app` + DMG Installer
- Windows: `StudyCenter.exe` + NSIS Installer
- Beide funktionieren standalone

**Testing:**
- App auf frischem macOS installieren
- App auf frischem Windows 10/11 installieren
- Alle Features funktionieren auf beiden Platforms

---

## 🎯 Success Criteria

**Nach Abschluss aller Steps:**
- ✅ Multi-Vault Support funktioniert
- ✅ Automatische Formelsammlungen werden generiert
- ✅ Tasks/Events werden zu Google gesynct
- ✅ File Watcher updated alles automatisch
- ✅ UI ist intuitiv und modern
- ✅ Obsidian Integration funktioniert
- ✅ App ist packageable und standalone lauffähig

---

## 📝 Notizen für Claude Code

- **Sprache:** C++ Backend (C++17 oder höher), TypeScript Frontend
- **Build Tools:** CMake für C++, Webpack für Frontend
- **Testing:** Manuelle Tests nach jedem Step, später Unit Tests
- **Documentation:** Code-Kommentare auf Englisch, User-Docs auf Deutsch
- **Git Workflow:** Feature Branches pro Step, Merge nach Testing

**Priority bei Bugs:**
1. Backend Crashes → Fix sofort
2. Sync-Fehler → High Priority
3. UI Glitches → Medium Priority
4. Feature Requests → Low Priority

---

## 🔄 Next Steps

**Start here:**
1. Step 1: Project Structure Setup
2. Step 2: Basic HTTP Server
3. Step 3: Electron Frontend Setup

**Bei Fragen:**
- Immer nachfragen bevor große Änderungen
- Code-Reviews nach jedem Step
- Bei Unsicherheit: Kleinere Sub-Steps machen

**Viel Erfolg! 🚀**
