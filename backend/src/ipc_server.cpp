#include "ipc_server.h"
#include "file_scanner.h"
#include "vault_manager.h"
#include "markdown_parser.h"
#include "content_block_extractor.h"
#include "formula_collection_generator.h"
#include "task_extractor.h"
#include "event_extractor.h"
#include "file_watcher.h"
#include "sse_manager.h"
#include "summary_generator.h"
#include "google_auth_manager.h"
#include "google_calendar_service.h"
#include "google_tasks_service.h"
#include "sync_state_manager.h"
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <iostream>
#include <fstream>
#include <map>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <algorithm>

namespace studycenter {

namespace {
    // Helper function to get current timestamp in ISO 8601 format
    std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto tt = std::chrono::system_clock::to_time_t(now);

        std::ostringstream oss;
        oss << std::put_time(std::gmtime(&tt), "%Y-%m-%dT%H:%M:%SZ");

        return oss.str();
    }

    // Helper function to check if a module/folder should be hidden
    // (folders starting with '.' like .trash, .obsidian, etc., and 'Root' for files in vault root)
    bool isHiddenModule(const std::string& moduleName) {
        if (moduleName.empty()) return true;
        if (moduleName[0] == '.') return true;
        if (moduleName == "Root") return true;  // Files directly in vault root
        return false;
    }
} // anonymous namespace

IPCServer::IPCServer(int port)
    : port_(port)
    , server_(std::make_unique<httplib::Server>())
    , vaultManager_(std::make_unique<VaultManager>())
    , sseManager_(std::make_unique<SSEManager>())
    , googleAuthManager_(std::make_unique<GoogleAuthManager>())
    , syncStateManager_(std::make_unique<SyncStateManager>())
    , running_(false)
{
    setupRoutes();
}

IPCServer::~IPCServer() {
    stop();
}

void IPCServer::setupRoutes() {
    // Health check endpoint
    server_->Get("/health", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning

        addCorsHeaders(res);
        res.set_content(R"({"status":"ok"})", "application/json");
    });

    // Ping endpoint
    server_->Get("/api/ping", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning

        addCorsHeaders(res);
        res.set_content(R"({"message":"pong"})", "application/json");
    });

    // Get all modules/subjects with statistics
    server_->Get("/api/modules", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        (void)req;

        addCorsHeaders(res);

        try {
            auto vaults = vaultManager_->listVaults();

            // If no vaults configured, return empty array
            if (vaults.empty()) {
                res.set_content("[]", "application/json");
                return;
            }

            // Use the first vault (or primary vault)
            const auto& vault = vaults[0];

            // Scan the vault to get all files
            FileScanner scanner;
            auto files = scanner.scanVault(vault.path);

            // Group files by module and collect statistics
            std::map<std::string, int> moduleNoteCounts;
            std::map<std::string, std::string> moduleLastUpdated;

            for (const auto& file : files) {
                // Skip hidden modules (folders starting with .)
                if (isHiddenModule(file.module)) {
                    continue;
                }

                moduleNoteCounts[file.module]++;

                // Track last updated time per module
                if (moduleLastUpdated.find(file.module) == moduleLastUpdated.end() ||
                    file.modified > moduleLastUpdated[file.module]) {
                    moduleLastUpdated[file.module] = file.modified;
                }
            }

            // Extract tasks and events from the vault
            TaskExtractor taskExtractor;
            EventExtractor eventExtractor;
            auto tasks = taskExtractor.extractFromVault(vault.path.string());
            auto events = eventExtractor.extractFromVault(vault.path.string());

            // Count open tasks per module (skip hidden modules)
            std::map<std::string, int> moduleOpenTasks;
            for (const auto& task : tasks) {
                if (!task.completed && !isHiddenModule(task.category)) {
                    moduleOpenTasks[task.category]++;
                }
            }

            // Find next event per module (skip hidden modules)
            std::map<std::string, Event> moduleNextEvent;
            std::string now = getCurrentTimestamp();
            for (const auto& event : events) {
                if (event.dateTime >= now && !isHiddenModule(event.category)) {
                    if (moduleNextEvent.find(event.category) == moduleNextEvent.end() ||
                        event.dateTime < moduleNextEvent[event.category].dateTime) {
                        moduleNextEvent[event.category] = event;
                    }
                }
            }

            // Build module list with colors
            static const std::vector<std::string> colors = {
                "#1976d2", "#2e7d32", "#ed6c02", "#9c27b0",
                "#00796b", "#c62828", "#1565c0", "#558b2f"
            };

            json modulesJson = json::array();
            size_t colorIndex = 0;

            for (const auto& [moduleName, noteCount] : moduleNoteCounts) {
                json moduleJson = {
                    {"name", moduleName},
                    {"noteCount", noteCount},
                    {"openTaskCount", moduleOpenTasks[moduleName]},
                    {"lastUpdated", moduleLastUpdated[moduleName]},
                    {"color", colors[colorIndex % colors.size()]}
                };

                // Add next event if exists
                if (moduleNextEvent.find(moduleName) != moduleNextEvent.end()) {
                    const auto& event = moduleNextEvent[moduleName];
                    moduleJson["nextEvent"] = {
                        {"id", event.id},
                        {"title", event.title},
                        {"category", event.category},
                        {"startTime", event.dateTime},
                        {"durationMinutes", event.durationMinutes},
                        {"sourceFile", event.sourceFile}
                    };
                }

                modulesJson.push_back(moduleJson);
                colorIndex++;
            }

            res.set_content(modulesJson.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Get notes for a specific module
    server_->Get(R"(/api/modules/([^/]+)/notes)", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            // Extract module name from URL
            std::string moduleName = req.matches[1];

            auto vaults = vaultManager_->listVaults();

            if (vaults.empty()) {
                res.set_content("[]", "application/json");
                return;
            }

            const auto& vault = vaults[0];

            // Scan the vault to get all files
            FileScanner scanner;
            auto files = scanner.scanVault(vault.path);

            // Filter files by module
            json notesJson = json::array();

            for (const auto& file : files) {
                if (file.module == moduleName) {
                    notesJson.push_back({
                        {"path", file.path.string()},
                        {"filename", file.filename},
                        {"modified", file.modified},
                        {"size", file.size},
                        {"module", file.module}
                    });
                }
            }

            res.set_content(notesJson.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Get formulas for a specific module
    server_->Get(R"(/api/modules/([^/]+)/formulas)", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            std::string moduleName = req.matches[1];

            auto vaults = vaultManager_->listVaults();

            if (vaults.empty()) {
                res.set_content("[]", "application/json");
                return;
            }

            const auto& vault = vaults[0];

            // Scan the vault to get all files for this module
            FileScanner scanner;
            auto files = scanner.scanVault(vault.path);

            // Parse each file and extract formulas
            MarkdownParser parser;
            ContentBlockExtractor extractor;

            json formulasJson = json::array();

            for (const auto& file : files) {
                if (file.module != moduleName) {
                    continue;
                }

                try {
                    auto doc = parser.parse(vault.path / file.path);
                    auto blocks = extractor.extract(doc, file.path.string());

                    for (const auto& block : blocks) {
                        if (block.type == BlockType::FORMULA) {
                            formulasJson.push_back({
                                {"id", std::to_string(formulasJson.size())},
                                {"content", block.content},
                                {"category", block.category},
                                {"sourceFile", block.sourceFile},
                                {"lineNumber", block.lineNumber}
                            });
                        }
                    }
                } catch (const std::exception& e) {
                    std::cerr << "[IPCServer] Error extracting formulas from " << file.path
                              << ": " << e.what() << std::endl;
                }
            }

            res.set_content(formulasJson.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Get tasks (optionally filtered by category)
    server_->Get("/api/tasks", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto vaults = vaultManager_->listVaults();

            if (vaults.empty()) {
                res.set_content("[]", "application/json");
                return;
            }

            const auto& vault = vaults[0];
            TaskExtractor extractor;
            auto tasks = extractor.extractFromVault(vault.path.string());

            // Filter by category if specified
            std::string category;
            if (req.has_param("category")) {
                category = req.get_param_value("category");
            }

            json tasksJson = json::array();
            for (const auto& task : tasks) {
                if (!category.empty() && task.category != category) {
                    continue;
                }
                tasksJson.push_back({
                    {"id", task.id},
                    {"title", task.title},
                    {"description", task.description},
                    {"category", task.category},
                    {"dueDate", task.dueDate},
                    {"completed", task.completed},
                    {"sourceFile", task.sourceFile},
                    {"lineNumber", task.lineNumber}
                });
            }

            res.set_content(tasksJson.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Get events (optionally filtered by category)
    server_->Get("/api/events", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto vaults = vaultManager_->listVaults();

            if (vaults.empty()) {
                res.set_content("[]", "application/json");
                return;
            }

            const auto& vault = vaults[0];
            EventExtractor extractor;
            auto events = extractor.extractFromVault(vault.path.string());

            // Filter by category if specified
            std::string category;
            if (req.has_param("category")) {
                category = req.get_param_value("category");
            }

            json eventsJson = json::array();
            for (const auto& event : events) {
                if (!category.empty() && event.category != category) {
                    continue;
                }
                eventsJson.push_back({
                    {"id", event.id},
                    {"title", event.title},
                    {"category", event.category},
                    {"startTime", event.dateTime},
                    {"durationMinutes", event.durationMinutes},
                    {"sourceFile", event.sourceFile},
                    {"lineNumber", event.lineNumber}
                });
            }

            res.set_content(eventsJson.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // POST /api/tasks/create - Create a new task in a module's task file
    server_->Post("/api/tasks/create", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            json requestBody = json::parse(req.body);

            std::string title = requestBody.value("title", "");
            std::string description = requestBody.value("description", "");
            std::string category = requestBody.value("category", "");
            std::string dueDate = requestBody.value("dueDate", "");

            if (title.empty() || category.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "Title and category are required"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path modulePath = vault.path / category;
            std::filesystem::path taskFile = modulePath / "Aufgaben.md";

            // Create module directory if needed
            if (!std::filesystem::exists(modulePath)) {
                std::filesystem::create_directories(modulePath);
            }

            // Create or append to task file
            bool fileExists = std::filesystem::exists(taskFile);
            std::ofstream outFile(taskFile, std::ios::app);

            if (!outFile) {
                res.status = 500;
                json errorResponse = {{"error", "Failed to open task file"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            if (!fileExists) {
                outFile << "# Aufgaben - " << category << "\n\n";
            }

            // Write task in #Task format
            outFile << "\n#Task\n";
            outFile << "- [ ] " << title;
            if (!dueDate.empty()) {
                outFile << " @due(" << dueDate << ")";
            }
            outFile << "\n";
            if (!description.empty()) {
                outFile << description << "\n";
            }
            outFile << "----\n";

            outFile.close();

            // Generate a simple ID
            std::string taskId = std::to_string(std::hash<std::string>{}(title + category + getCurrentTimestamp()));

            json response = {
                {"id", taskId},
                {"title", title},
                {"description", description},
                {"category", category},
                {"dueDate", dueDate},
                {"completed", false},
                {"sourceFile", taskFile.string()}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const json::exception& e) {
            res.status = 400;
            json errorResponse = {{"error", std::string("Invalid JSON: ") + e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // POST /api/events/create - Create a new event in a module's event file
    server_->Post("/api/events/create", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            json requestBody = json::parse(req.body);

            std::string title = requestBody.value("title", "");
            std::string category = requestBody.value("category", "");
            std::string startTime = requestBody.value("startTime", "");
            int durationMinutes = requestBody.value("durationMinutes", 60);

            if (title.empty() || category.empty() || startTime.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "Title, category and startTime are required"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path modulePath = vault.path / category;
            std::filesystem::path eventFile = modulePath / "Termine.md";

            // Create module directory if needed
            if (!std::filesystem::exists(modulePath)) {
                std::filesystem::create_directories(modulePath);
            }

            // Create or append to event file
            bool fileExists = std::filesystem::exists(eventFile);
            std::ofstream outFile(eventFile, std::ios::app);

            if (!outFile) {
                res.status = 500;
                json errorResponse = {{"error", "Failed to open event file"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            if (!fileExists) {
                outFile << "# Termine - " << category << "\n\n";
            }

            // Write event in #Event format
            outFile << "\n#Event\n";
            outFile << "**" << title << "**\n";
            outFile << "Datum: " << startTime << "\n";
            outFile << "Dauer: " << durationMinutes << " Minuten\n";
            outFile << "----\n";

            outFile.close();

            // Generate a simple ID
            std::string eventId = std::to_string(std::hash<std::string>{}(title + category + startTime));

            json response = {
                {"id", eventId},
                {"title", title},
                {"category", category},
                {"startTime", startTime},
                {"durationMinutes", durationMinutes},
                {"sourceFile", eventFile.string()}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const json::exception& e) {
            res.status = 400;
            json errorResponse = {{"error", std::string("Invalid JSON: ") + e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // GET /api/modules/:moduleName/files - Get file tree for a module
    server_->Get(R"(/api/modules/([^/]+)/files)", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            std::string moduleName = req.matches[1];

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.set_content("{\"type\":\"folder\",\"name\":\"\",\"children\":[]}", "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path modulePath = vault.path / moduleName;

            if (!std::filesystem::exists(modulePath)) {
                res.status = 404;
                json errorResponse = {{"error", "Module not found"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            FileScanner scanner;
            auto tree = scanner.scanModuleTree(modulePath, vault.path);

            // Convert to JSON recursively
            std::function<json(const FileTreeEntry&)> toJson = [&](const FileTreeEntry& entry) -> json {
                json j = {
                    {"name", entry.name},
                    {"path", entry.path},
                    {"type", entry.type},
                    {"extension", entry.extension},
                    {"size", entry.size},
                    {"modified", entry.modified},
                    {"isSystemFile", entry.isSystemFile}
                };

                if (entry.type == "folder") {
                    j["children"] = json::array();
                    for (const auto& child : entry.children) {
                        j["children"].push_back(toJson(child));
                    }
                }

                return j;
            };

            res.set_content(toJson(tree).dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // PUT /api/tasks/:taskId/status - Update task completion status
    server_->Put(R"(/api/tasks/([^/]+)/status)", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            std::string taskId = req.matches[1];
            json requestBody = json::parse(req.body);

            bool completed = requestBody.value("completed", false);
            std::string sourceFile = requestBody.value("sourceFile", "");
            int lineNumber = requestBody.value("lineNumber", 0);

            if (sourceFile.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "sourceFile is required"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path filePath = vault.path / sourceFile;

            if (!std::filesystem::exists(filePath)) {
                res.status = 404;
                json errorResponse = {{"error", "Source file not found"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Read the file
            std::ifstream inFile(filePath);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(inFile, line)) {
                lines.push_back(line);
            }
            inFile.close();

            // Find and update the task checkbox
            bool found = false;
            for (size_t i = 0; i < lines.size(); i++) {
                std::string& currentLine = lines[i];
                // Look for checkbox patterns - [ ] or [x]
                size_t checkboxPos = currentLine.find("- [ ]");
                size_t checkedPos = currentLine.find("- [x]");

                if (checkboxPos != std::string::npos || checkedPos != std::string::npos) {
                    // Check if this is around the expected line number (±5 lines tolerance)
                    if (lineNumber == 0 || (i >= (size_t)std::max(0, lineNumber - 5) && i <= (size_t)(lineNumber + 5))) {
                        if (completed && checkboxPos != std::string::npos) {
                            // Mark as completed
                            currentLine.replace(checkboxPos, 5, "- [x]");
                            found = true;
                            break;
                        } else if (!completed && checkedPos != std::string::npos) {
                            // Mark as incomplete
                            currentLine.replace(checkedPos, 5, "- [ ]");
                            found = true;
                            break;
                        }
                    }
                }
            }

            if (!found) {
                res.status = 404;
                json errorResponse = {{"error", "Task checkbox not found in file"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Write the file back
            std::ofstream outFile(filePath);
            for (const auto& l : lines) {
                outFile << l << "\n";
            }
            outFile.close();

            json response = {
                {"success", true},
                {"taskId", taskId},
                {"completed", completed}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const json::exception& e) {
            res.status = 400;
            json errorResponse = {{"error", std::string("Invalid JSON: ") + e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // DELETE /api/tasks/:taskId - Delete a task
    server_->Delete(R"(/api/tasks/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            std::string taskId = req.matches[1];

            // Get sourceFile and lineNumber from query params or body
            std::string sourceFile = req.get_param_value("sourceFile");
            int lineNumber = 0;
            std::string lineNumStr = req.get_param_value("lineNumber");
            if (!lineNumStr.empty()) {
                lineNumber = std::stoi(lineNumStr);
            }

            if (sourceFile.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "sourceFile query parameter is required"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path filePath = vault.path / sourceFile;

            if (!std::filesystem::exists(filePath)) {
                res.status = 404;
                json errorResponse = {{"error", "Source file not found"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Read the file
            std::ifstream inFile(filePath);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(inFile, line)) {
                lines.push_back(line);
            }
            inFile.close();

            // Find and remove the task block (#Task ... ----)
            bool found = false;
            size_t startLine = 0;
            size_t endLine = 0;

            for (size_t i = 0; i < lines.size(); i++) {
                if (lines[i].find("#Task") != std::string::npos) {
                    // Check if this is around the expected line number
                    if (lineNumber == 0 || (i >= (size_t)std::max(0, lineNumber - 2) && i <= (size_t)(lineNumber + 2))) {
                        startLine = i;
                        // Find the end delimiter
                        for (size_t j = i + 1; j < lines.size(); j++) {
                            if (lines[j].find("----") != std::string::npos || lines[j].find("#Task") != std::string::npos || lines[j].find("#Event") != std::string::npos || lines[j].find("#Formula") != std::string::npos) {
                                endLine = (lines[j].find("----") != std::string::npos) ? j : j - 1;
                                found = true;
                                break;
                            }
                        }
                        if (!found) {
                            // Task block goes to end of file
                            endLine = lines.size() - 1;
                            found = true;
                        }
                        break;
                    }
                }
            }

            if (!found) {
                res.status = 404;
                json errorResponse = {{"error", "Task block not found in file"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Remove the task block
            lines.erase(lines.begin() + startLine, lines.begin() + endLine + 1);

            // Write the file back
            std::ofstream outFile(filePath);
            for (const auto& l : lines) {
                outFile << l << "\n";
            }
            outFile.close();

            json response = {
                {"success", true},
                {"taskId", taskId},
                {"message", "Task deleted successfully"}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // DELETE /api/events/:eventId - Delete an event
    server_->Delete(R"(/api/events/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            std::string eventId = req.matches[1];

            // Get sourceFile and lineNumber from query params
            std::string sourceFile = req.get_param_value("sourceFile");
            int lineNumber = 0;
            std::string lineNumStr = req.get_param_value("lineNumber");
            if (!lineNumStr.empty()) {
                lineNumber = std::stoi(lineNumStr);
            }

            if (sourceFile.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "sourceFile query parameter is required"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path filePath = vault.path / sourceFile;

            if (!std::filesystem::exists(filePath)) {
                res.status = 404;
                json errorResponse = {{"error", "Source file not found"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Read the file
            std::ifstream inFile(filePath);
            std::vector<std::string> lines;
            std::string line;
            while (std::getline(inFile, line)) {
                lines.push_back(line);
            }
            inFile.close();

            // Find and remove the event block (#Event ... ----)
            bool found = false;
            size_t startLine = 0;
            size_t endLine = 0;

            for (size_t i = 0; i < lines.size(); i++) {
                if (lines[i].find("#Event") != std::string::npos) {
                    // Check if this is around the expected line number
                    if (lineNumber == 0 || (i >= (size_t)std::max(0, lineNumber - 2) && i <= (size_t)(lineNumber + 2))) {
                        startLine = i;
                        // Find the end delimiter
                        for (size_t j = i + 1; j < lines.size(); j++) {
                            if (lines[j].find("----") != std::string::npos || lines[j].find("#Task") != std::string::npos || lines[j].find("#Event") != std::string::npos || lines[j].find("#Formula") != std::string::npos) {
                                endLine = (lines[j].find("----") != std::string::npos) ? j : j - 1;
                                found = true;
                                break;
                            }
                        }
                        if (!found) {
                            // Event block goes to end of file
                            endLine = lines.size() - 1;
                            found = true;
                        }
                        break;
                    }
                }
            }

            if (!found) {
                res.status = 404;
                json errorResponse = {{"error", "Event block not found in file"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Remove the event block
            lines.erase(lines.begin() + startLine, lines.begin() + endLine + 1);

            // Write the file back
            std::ofstream outFile(filePath);
            for (const auto& l : lines) {
                outFile << l << "\n";
            }
            outFile.close();

            json response = {
                {"success", true},
                {"eventId", eventId},
                {"message", "Event deleted successfully"}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Analytics endpoint
    server_->Get("/api/analytics", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        (void)req;

        addCorsHeaders(res);

        try {
            auto vaults = vaultManager_->listVaults();

            if (vaults.empty()) {
                json response = {
                    {"notesByModule", json::array()},
                    {"taskStats", {{"completed", 0}, {"pending", 0}}},
                    {"notesOverTime", json::array()},
                    {"topTags", json::array()},
                    {"totalNotes", 0},
                    {"totalTasks", 0},
                    {"totalEvents", 0}
                };
                res.set_content(response.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];

            // Scan vault for files
            FileScanner scanner;
            auto files = scanner.scanVault(vault.path);

            // Count notes by module
            std::map<std::string, int> notesByModule;
            std::map<std::string, int> notesByDate;
            std::map<std::string, int> tagCounts;

            for (const auto& file : files) {
                notesByModule[file.module]++;

                // Extract date (first 10 chars of modified timestamp)
                if (file.modified.length() >= 10) {
                    std::string date = file.modified.substr(0, 10);
                    notesByDate[date]++;
                }

                // Parse file for tags (simple extraction)
                std::ifstream inFile(file.path);
                if (inFile) {
                    std::string line;
                    bool inFrontmatter = false;
                    while (std::getline(inFile, line)) {
                        if (line == "---") {
                            inFrontmatter = !inFrontmatter;
                            continue;
                        }
                        // Look for tags in frontmatter
                        if (inFrontmatter && line.find("tags:") != std::string::npos) {
                            // Extract tags from line like "tags: [Tag1, Tag2]"
                            size_t start = line.find('[');
                            size_t end = line.find(']');
                            if (start != std::string::npos && end != std::string::npos) {
                                std::string tagsStr = line.substr(start + 1, end - start - 1);
                                std::stringstream ss(tagsStr);
                                std::string tag;
                                while (std::getline(ss, tag, ',')) {
                                    // Trim whitespace
                                    tag.erase(0, tag.find_first_not_of(" \t"));
                                    tag.erase(tag.find_last_not_of(" \t") + 1);
                                    if (!tag.empty()) {
                                        tagCounts[tag]++;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Extract tasks
            TaskExtractor taskExtractor;
            auto tasks = taskExtractor.extractFromVault(vault.path.string());
            int completedTasks = 0;
            int pendingTasks = 0;
            for (const auto& task : tasks) {
                if (task.completed) {
                    completedTasks++;
                } else {
                    pendingTasks++;
                }
            }

            // Extract events
            EventExtractor eventExtractor;
            auto events = eventExtractor.extractFromVault(vault.path.string());

            // Build notesByModule array
            json notesByModuleJson = json::array();
            for (const auto& [module, count] : notesByModule) {
                notesByModuleJson.push_back({
                    {"module", module},
                    {"count", count}
                });
            }

            // Build notesOverTime array (last 7 days)
            json notesOverTimeJson = json::array();
            std::vector<std::pair<std::string, int>> sortedDates(notesByDate.begin(), notesByDate.end());
            std::sort(sortedDates.begin(), sortedDates.end());
            // Take last 7 entries
            size_t startIdx = sortedDates.size() > 7 ? sortedDates.size() - 7 : 0;
            for (size_t i = startIdx; i < sortedDates.size(); i++) {
                // Format date nicely (DD.MM)
                std::string date = sortedDates[i].first;
                if (date.length() >= 10) {
                    date = date.substr(8, 2) + "." + date.substr(5, 2);
                }
                notesOverTimeJson.push_back({
                    {"date", date},
                    {"count", sortedDates[i].second}
                });
            }

            // Build topTags array (top 5)
            std::vector<std::pair<std::string, int>> sortedTags(tagCounts.begin(), tagCounts.end());
            std::sort(sortedTags.begin(), sortedTags.end(),
                [](const auto& a, const auto& b) { return a.second > b.second; });
            json topTagsJson = json::array();
            for (size_t i = 0; i < std::min(sortedTags.size(), size_t(5)); i++) {
                topTagsJson.push_back(sortedTags[i].first);
            }

            json response = {
                {"notesByModule", notesByModuleJson},
                {"taskStats", {{"completed", completedTasks}, {"pending", pendingTasks}}},
                {"notesOverTime", notesOverTimeJson},
                {"topTags", topTagsJson},
                {"totalNotes", files.size()},
                {"totalTasks", tasks.size()},
                {"totalEvents", events.size()}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Full-text search across all content
    server_->Get("/api/search", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            // Get search query
            if (!req.has_param("q")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'q' parameter"})", "application/json");
                return;
            }

            std::string query = req.get_param_value("q");
            if (query.empty()) {
                res.set_content("[]", "application/json");
                return;
            }

            // Convert query to lowercase for case-insensitive search
            std::string queryLower = query;
            std::transform(queryLower.begin(), queryLower.end(), queryLower.begin(), ::tolower);

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.set_content("[]", "application/json");
                return;
            }

            const auto& vault = vaults[0];
            json resultsJson = json::array();

            // Search in notes (files)
            FileScanner scanner;
            auto files = scanner.scanVault(vault.path);

            for (const auto& file : files) {
                std::string titleLower = file.filename;
                std::transform(titleLower.begin(), titleLower.end(), titleLower.begin(), ::tolower);

                std::string moduleLower = file.module;
                std::transform(moduleLower.begin(), moduleLower.end(), moduleLower.begin(), ::tolower);

                if (titleLower.find(queryLower) != std::string::npos ||
                    moduleLower.find(queryLower) != std::string::npos) {

                    // Read first few lines for snippet
                    std::string snippet;
                    std::ifstream inFile(file.path);
                    if (inFile) {
                        std::string line;
                        int lineCount = 0;
                        bool inFrontmatter = false;
                        while (std::getline(inFile, line) && lineCount < 5) {
                            if (line == "---") {
                                inFrontmatter = !inFrontmatter;
                                continue;
                            }
                            if (!inFrontmatter && !line.empty() && line[0] != '#') {
                                if (!snippet.empty()) snippet += " ";
                                snippet += line;
                                lineCount++;
                            }
                        }
                        if (snippet.length() > 100) {
                            snippet = snippet.substr(0, 100);
                        }
                    }

                    resultsJson.push_back({
                        {"type", "note"},
                        {"title", file.filename},
                        {"category", file.module},
                        {"snippet", snippet},
                        {"path", file.path.string()}
                    });
                }
            }

            // Search in tasks
            TaskExtractor taskExtractor;
            auto tasks = taskExtractor.extractFromVault(vault.path.string());

            for (const auto& task : tasks) {
                std::string titleLower = task.title;
                std::transform(titleLower.begin(), titleLower.end(), titleLower.begin(), ::tolower);

                std::string descLower = task.description;
                std::transform(descLower.begin(), descLower.end(), descLower.begin(), ::tolower);

                if (titleLower.find(queryLower) != std::string::npos ||
                    descLower.find(queryLower) != std::string::npos) {
                    resultsJson.push_back({
                        {"type", "task"},
                        {"title", task.title},
                        {"category", task.category},
                        {"snippet", task.description},
                        {"path", task.sourceFile}
                    });
                }
            }

            // Search in events
            EventExtractor eventExtractor;
            auto events = eventExtractor.extractFromVault(vault.path.string());

            for (const auto& event : events) {
                std::string titleLower = event.title;
                std::transform(titleLower.begin(), titleLower.end(), titleLower.begin(), ::tolower);

                std::string descLower = event.description;
                std::transform(descLower.begin(), descLower.end(), descLower.begin(), ::tolower);

                if (titleLower.find(queryLower) != std::string::npos ||
                    descLower.find(queryLower) != std::string::npos) {
                    resultsJson.push_back({
                        {"type", "event"},
                        {"title", event.title},
                        {"category", event.category},
                        {"snippet", event.dateTime + " - " + event.location},
                        {"path", event.sourceFile}
                    });
                }
            }

            // Limit results
            if (resultsJson.size() > 10) {
                json limitedResults = json::array();
                for (size_t i = 0; i < 10; i++) {
                    limitedResults.push_back(resultsJson[i]);
                }
                res.set_content(limitedResults.dump(), "application/json");
            } else {
                res.set_content(resultsJson.dump(), "application/json");
            }

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Get upcoming deadlines (tasks due today, events today/tomorrow)
    server_->Get("/api/deadlines", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        (void)req;

        addCorsHeaders(res);

        try {
            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                json response = {
                    {"tasks", json::array()},
                    {"events", json::array()},
                    {"pendingTaskCount", 0}
                };
                res.set_content(response.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];

            // Get current date
            auto now = std::chrono::system_clock::now();
            auto nowTime = std::chrono::system_clock::to_time_t(now);
            std::tm* nowTm = std::localtime(&nowTime);

            // Format today's date as YYYY-MM-DD
            std::ostringstream todayOss;
            todayOss << std::put_time(nowTm, "%Y-%m-%d");
            std::string todayStr = todayOss.str();

            // Calculate tomorrow
            auto tomorrow = now + std::chrono::hours(24);
            auto tomorrowTime = std::chrono::system_clock::to_time_t(tomorrow);
            std::tm* tomorrowTm = std::localtime(&tomorrowTime);
            std::ostringstream tomorrowOss;
            tomorrowOss << std::put_time(tomorrowTm, "%Y-%m-%d");
            std::string tomorrowStr = tomorrowOss.str();

            json tasksJson = json::array();
            json eventsJson = json::array();
            int pendingTaskCount = 0;

            // Extract tasks due today
            TaskExtractor taskExtractor;
            auto tasks = taskExtractor.extractFromVault(vault.path.string());

            for (const auto& task : tasks) {
                // Count all pending tasks
                if (!task.completed) {
                    pendingTaskCount++;
                }

                // Check if due today
                if (!task.completed && !task.dueDate.empty()) {
                    // dueDate is in format YYYY-MM-DD
                    if (task.dueDate == todayStr) {
                        tasksJson.push_back({
                            {"type", "task"},
                            {"title", task.title},
                            {"category", task.category},
                            {"dueDate", task.dueDate},
                            {"sourceFile", task.sourceFile}
                        });
                    }
                }
            }

            // Extract events today or tomorrow
            EventExtractor eventExtractor;
            auto events = eventExtractor.extractFromVault(vault.path.string());

            for (const auto& event : events) {
                // dateTime is in ISO format, extract just the date part
                std::string eventDate;
                if (event.dateTime.length() >= 10) {
                    eventDate = event.dateTime.substr(0, 10);
                }

                if (eventDate == todayStr || eventDate == tomorrowStr) {
                    eventsJson.push_back({
                        {"type", "event"},
                        {"title", event.title},
                        {"category", event.category},
                        {"dueDate", event.dateTime},
                        {"sourceFile", event.sourceFile}
                    });
                }
            }

            json response = {
                {"tasks", tasksJson},
                {"events", eventsJson},
                {"pendingTaskCount", pendingTaskCount}
            };

            res.set_content(response.dump(), "application/json");
            std::cout << "[HTTP] GET /api/deadlines -> 200" << std::endl;

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Create a new note
    server_->Post("/api/create-note", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("module") || !requestBody.contains("title")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'module' or 'title' parameter"})", "application/json");
                return;
            }

            std::string module = requestBody["module"];
            std::string title = requestBody["title"];
            std::string templateName = requestBody.value("template", "standard");

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path modulePath = vault.path / module;
            std::filesystem::path filePath = modulePath / (title + ".md");

            // Create module directory if it doesn't exist
            if (!std::filesystem::exists(modulePath)) {
                std::filesystem::create_directories(modulePath);
            }

            // Check if file already exists
            if (std::filesystem::exists(filePath)) {
                res.status = 409;
                json errorResponse = {{"error", "File already exists"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Generate content based on template
            std::ostringstream content;
            content << "---\n";
            content << "title: " << title << "\n";
            content << "date: " << getCurrentTimestamp() << "\n";
            content << "tags: [" << module << "]\n";
            content << "---\n\n";
            content << "# " << title << "\n\n";

            if (templateName == "vorlesung") {
                content << "## Themen\n\n";
                content << "- \n\n";
                content << "## Notizen\n\n";
                content << "\n\n";
                content << "## Fragen\n\n";
                content << "- [ ] \n";
            } else if (templateName == "uebung") {
                content << "## Aufgaben\n\n";
                content << "### Aufgabe 1\n\n";
                content << "- [ ] Aufgabe lösen\n\n";
                content << "## Lösungen\n\n";
            } else if (templateName == "zusammenfassung") {
                content << "## Kernkonzepte\n\n";
                content << "1. \n\n";
                content << "## Wichtige Formeln\n\n";
                content << "#Formel=" << module << "\n";
                content << "$$\n\n$$\n";
                content << "----\n\n";
                content << "## Zusammenfassung\n\n";
            } else {
                // Standard template
                content << "## Inhalt\n\n";
                content << "\n";
            }

            // Write file
            std::ofstream outFile(filePath);
            if (!outFile) {
                res.status = 500;
                json errorResponse = {{"error", "Failed to create file"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }
            outFile << content.str();
            outFile.close();

            json response = {
                {"path", filePath.string()},
                {"created", getCurrentTimestamp()}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const json::exception& e) {
            res.status = 400;
            json errorResponse = {{"error", std::string("Invalid JSON: ") + e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Open file in Obsidian
    server_->Post("/api/open-in-obsidian", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("filePath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'filePath' parameter"})", "application/json");
                return;
            }

            std::string filePath = requestBody["filePath"];

            // Get the vault name for the Obsidian URI
            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path vaultPath = vault.path;
            std::filesystem::path fullPath(filePath);

            // Make path relative to vault if it's absolute
            std::string relativePath;
            if (fullPath.is_absolute()) {
                // Check if file is inside vault
                auto relPath = std::filesystem::relative(fullPath, vaultPath);
                if (relPath.string().find("..") == 0) {
                    // File is outside vault, try to use as-is
                    relativePath = filePath;
                } else {
                    relativePath = relPath.string();
                }
            } else {
                relativePath = filePath;
            }

            // Remove .md extension for Obsidian URI (Obsidian expects path without extension)
            if (relativePath.length() > 3 && relativePath.substr(relativePath.length() - 3) == ".md") {
                relativePath = relativePath.substr(0, relativePath.length() - 3);
            }

            // URL encode function for query parameters
            auto urlEncode = [](const std::string& str) -> std::string {
                std::string encoded;
                for (unsigned char c : str) {
                    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/') {
                        encoded += c;
                    } else if (c == ' ') {
                        encoded += "%20";
                    } else {
                        char hex[4];
                        std::snprintf(hex, sizeof(hex), "%%%02X", c);
                        encoded += hex;
                    }
                }
                return encoded;
            };

            // Construct Obsidian URI
            // Format: obsidian://open?vault=VaultName&file=path/to/file (without .md)
            std::string encodedVaultName = urlEncode(vault.name);
            std::string encodedPath = urlEncode(relativePath);
            std::string obsidianUri = "obsidian://open?vault=" + encodedVaultName + "&file=" + encodedPath;

            std::cout << "[IPCServer] Opening Obsidian URI: " << obsidianUri << std::endl;

            // Open Obsidian URI using system command
#ifdef __APPLE__
            std::string command = "open \"" + obsidianUri + "\"";
#elif _WIN32
            std::string command = "start \"\" \"" + obsidianUri + "\"";
#else
            std::string command = "xdg-open \"" + obsidianUri + "\"";
#endif

            int result = std::system(command.c_str());

            if (result == 0) {
                json response = {{"success", true}, {"uri", obsidianUri}};
                res.set_content(response.dump(), "application/json");
            } else {
                res.status = 500;
                json errorResponse = {{"error", "Failed to open Obsidian"}};
                res.set_content(errorResponse.dump(), "application/json");
            }

        } catch (const json::exception& e) {
            res.status = 400;
            json errorResponse = {{"error", std::string("Invalid JSON: ") + e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Export module notes as combined markdown
    server_->Get("/api/export/module", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            if (!req.has_param("name")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'name' parameter"})", "application/json");
                return;
            }

            std::string moduleName = req.get_param_value("name");

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path modulePath = vault.path / moduleName;

            if (!std::filesystem::exists(modulePath)) {
                res.status = 404;
                json errorResponse = {{"error", "Module not found"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Combine all markdown files
            std::ostringstream combined;
            combined << "# " << moduleName << " - Gesammelte Notizen\n\n";
            combined << "Exportiert am " << getCurrentTimestamp() << "\n\n";
            combined << "---\n\n";

            for (const auto& entry : std::filesystem::directory_iterator(modulePath)) {
                if (entry.is_regular_file() && entry.path().extension() == ".md") {
                    std::ifstream file(entry.path());
                    if (file) {
                        combined << "## " << entry.path().stem().string() << "\n\n";

                        std::string line;
                        bool inFrontmatter = false;
                        bool firstFrontmatter = true;
                        while (std::getline(file, line)) {
                            if (line == "---") {
                                if (firstFrontmatter) {
                                    inFrontmatter = !inFrontmatter;
                                    if (!inFrontmatter) firstFrontmatter = false;
                                }
                                continue;
                            }
                            if (!inFrontmatter) {
                                combined << line << "\n";
                            }
                        }
                        combined << "\n---\n\n";
                    }
                }
            }

            // Return as downloadable file
            res.set_header("Content-Disposition",
                "attachment; filename=\"" + moduleName + "_export.md\"");
            res.set_content(combined.str(), "text/markdown");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Export formulas for a module
    server_->Get("/api/export/formulas", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            if (!req.has_param("module")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'module' parameter"})", "application/json");
                return;
            }

            std::string moduleName = req.get_param_value("module");

            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            std::filesystem::path modulePath = vault.path / moduleName;

            // Build markdown from formula blocks
            std::ostringstream content;
            content << "# Formelsammlung: " << moduleName << "\n\n";
            content << "Exportiert am " << getCurrentTimestamp() << "\n\n";
            content << "---\n\n";

            int count = 0;
            ContentBlockExtractor extractor;
            MarkdownParser parser;

            // Scan module files for formula blocks
            if (std::filesystem::exists(modulePath)) {
                for (const auto& entry : std::filesystem::directory_iterator(modulePath)) {
                    if (entry.is_regular_file() && entry.path().extension() == ".md") {
                        std::ifstream file(entry.path());
                        if (file) {
                            std::stringstream buffer;
                            buffer << file.rdbuf();
                            std::string fileContent = buffer.str();

                            auto doc = parser.parse(fileContent);
                            auto blocks = extractor.extract(doc, entry.path().string());

                            for (const auto& block : blocks) {
                                if (block.type == BlockType::FORMULA) {
                                    content << "## Formel " << (count + 1) << "\n\n";
                                    content << block.content << "\n\n";
                                    content << "*Quelle: " << entry.path().filename().string() << "*\n\n";
                                    content << "---\n\n";
                                    count++;
                                }
                            }
                        }
                    }
                }
            }

            if (count == 0) {
                content << "*Keine Formeln für dieses Modul gefunden.*\n";
            }

            res.set_header("Content-Disposition",
                "attachment; filename=\"Formelsammlung_" + moduleName + ".md\"");
            res.set_content(content.str(), "text/markdown");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Create backup of vault as ZIP
    server_->Post("/api/backup", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        (void)req;

        addCorsHeaders(res);

        try {
            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];

            // Get user's Downloads folder
            const char* home = std::getenv("HOME");
            if (!home) {
                res.status = 500;
                json errorResponse = {{"error", "Could not determine home directory"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            std::filesystem::path downloadsPath = std::filesystem::path(home) / "Downloads";

            // Create timestamp for filename
            std::string timestamp = getCurrentTimestamp();
            // Replace colons with dashes for filename
            std::replace(timestamp.begin(), timestamp.end(), ':', '-');
            timestamp = timestamp.substr(0, 19); // Remove timezone

            std::string backupName = "StudyCenter_Backup_" + timestamp + ".tar.gz";
            std::filesystem::path backupPath = downloadsPath / backupName;

            // Use system tar command to create backup
            std::string command = "tar -czf \"" + backupPath.string() + "\" -C \"" +
                vault.path.parent_path().string() + "\" \"" + vault.path.filename().string() + "\"";

            int result = std::system(command.c_str());

            if (result != 0) {
                res.status = 500;
                json errorResponse = {{"error", "Failed to create backup"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            json response = {
                {"path", backupPath.string()},
                {"size", std::filesystem::file_size(backupPath)},
                {"created", getCurrentTimestamp()}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Scan vault endpoint
    server_->Post("/api/scan-vault", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            // Parse request body
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("path")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'path' parameter"})", "application/json");
                return;
            }

            std::string vaultPath = requestBody["path"];

            // Scan the vault
            FileScanner scanner;
            auto files = scanner.scanVault(vaultPath);

            // Convert to JSON
            json filesJson = json::array();
            for (const auto& file : files) {
                filesJson.push_back({
                    {"path", file.path.string()},
                    {"filename", file.filename},
                    {"size", file.size},
                    {"modified", file.modified},
                    {"module", file.module}
                });
            }

            json response = {
                {"data", filesJson}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::filesystem::filesystem_error& e) {
            res.status = 400;
            json errorResponse = {
                {"error", e.what()}
            };
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const json::exception& e) {
            res.status = 400;
            json errorResponse = {
                {"error", std::string("Invalid JSON: ") + e.what()}
            };
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {
                {"error", e.what()}
            };
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Vault Management Endpoints

    // List all vaults
    server_->Get("/api/vaults/list", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        (void)req;

        addCorsHeaders(res);

        try {
            auto vaults = vaultManager_->listVaults();

            json vaultsJson = json::array();
            for (const auto& vault : vaults) {
                vaultsJson.push_back({
                    {"id", vault.id},
                    {"name", vault.name},
                    {"path", vault.path.string()},
                    {"created", vault.created}
                });
            }

            res.set_content(vaultsJson.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Add a new vault
    server_->Post("/api/vaults/add", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("name") || !requestBody.contains("path")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'name' or 'path' parameter"})", "application/json");
                return;
            }

            std::string name = requestBody["name"];
            std::string path = requestBody["path"];

            auto vault = vaultManager_->addVault(name, path);

            json response = {
                {"id", vault.id},
                {"name", vault.name},
                {"path", vault.path.string()},
                {"created", vault.created}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::invalid_argument& e) {
            res.status = 400;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::runtime_error& e) {
            res.status = 409; // Conflict
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Remove a vault
    server_->Delete(R"(/api/vaults/remove/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            std::string id = req.matches[1];

            bool removed = vaultManager_->removeVault(id);

            if (removed) {
                json response = {{"success", true}};
                res.set_content(response.dump(), "application/json");
            } else {
                res.status = 404;
                json errorResponse = {{"error", "Vault not found"}};
                res.set_content(errorResponse.dump(), "application/json");
            }

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Parse markdown file
    server_->Post("/api/parse-file", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("filePath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'filePath' parameter"})", "application/json");
                return;
            }

            std::string filePath = requestBody["filePath"];

            // Parse the file
            MarkdownParser parser;
            auto doc = parser.parse(filePath);

            // Convert to JSON
            json frontmatterJson = doc.frontmatter;
            json headingsJson = doc.headings;
            json linksJson = doc.links;

            json response = {
                {"frontmatter", frontmatterJson},
                {"body", doc.body},
                {"headings", headingsJson},
                {"links", linksJson}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::runtime_error& e) {
            res.status = 400;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Extract content blocks
    server_->Post("/api/extract-blocks", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("filePath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'filePath' parameter"})", "application/json");
                return;
            }

            std::string filePath = requestBody["filePath"];

            // Parse the markdown file
            MarkdownParser parser;
            auto doc = parser.parse(filePath);

            // Extract content blocks
            ContentBlockExtractor extractor;
            auto blocks = extractor.extract(doc, filePath);

            // Convert to JSON
            json blocksJson = json::array();
            for (const auto& block : blocks) {
                std::string typeStr;
                switch (block.type) {
                    case BlockType::FORMULA: typeStr = "FORMULA"; break;
                    case BlockType::TASK: typeStr = "TASK"; break;
                    case BlockType::EVENT: typeStr = "EVENT"; break;
                    case BlockType::SUMMARY: typeStr = "SUMMARY"; break;
                }

                blocksJson.push_back({
                    {"type", typeStr},
                    {"category", block.category},
                    {"content", block.content},
                    {"sourceFile", block.sourceFile},
                    {"lineNumber", block.lineNumber}
                });
            }

            json response = {
                {"data", blocksJson}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::runtime_error& e) {
            res.status = 400;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Generate formula collections
    server_->Post("/api/generate-formulas", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            // Get vault path from request or use first configured vault
            std::string vaultPath;
            if (requestBody.contains("vaultPath")) {
                vaultPath = requestBody["vaultPath"];
            } else {
                // Use first configured vault
                auto vaults = vaultManager_->listVaults();
                if (vaults.empty()) {
                    res.status = 400;
                    json errorResponse = {{"error", "No vault configured"}};
                    res.set_content(errorResponse.dump(), "application/json");
                    return;
                }
                vaultPath = vaults[0].path.string();
            }

            FormulaCollectionGenerator generator;

            // Check if category is specified
            if (requestBody.contains("category")) {
                // Generate for specific category
                std::string category = requestBody["category"];
                auto outputPath = generator.generate(vaultPath, category);

                json response = {
                    {"success", true},
                    {"category", category},
                    {"path", outputPath.string()}
                };

                res.set_content(response.dump(), "application/json");

            } else {
                // Generate for all categories
                auto results = generator.generateAll(vaultPath);

                // Convert map to JSON
                json resultsJson = json::object();
                for (const auto& [category, path] : results) {
                    resultsJson[category] = path.string();
                }

                json response = {
                    {"success", true},
                    {"generated", results.size()},
                    {"files", resultsJson}
                };

                res.set_content(response.dump(), "application/json");
            }

        } catch (const std::runtime_error& e) {
            res.status = 400;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Generate summary collections
    server_->Post("/api/generate-summaries", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("vaultPath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'vaultPath' parameter"})", "application/json");
                return;
            }

            std::string vaultPath = requestBody["vaultPath"];
            SummaryGenerator generator;

            // Check if category is specified
            if (requestBody.contains("category")) {
                // Generate for specific category
                std::string category = requestBody["category"];
                auto outputPath = generator.generate(vaultPath, category);

                json response = {
                    {"success", true},
                    {"category", category},
                    {"outputPath", outputPath.string()}
                };

                res.set_content(response.dump(), "application/json");

            } else {
                // Generate for all categories
                auto results = generator.generateAll(vaultPath);

                // Convert map to JSON
                json resultsJson = json::object();
                for (const auto& [category, path] : results) {
                    resultsJson[category] = path.string();
                }

                json response = {
                    {"success", true},
                    {"generated", results.size()},
                    {"files", resultsJson}
                };

                res.set_content(response.dump(), "application/json");
            }

        } catch (const std::runtime_error& e) {
            res.status = 400;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Extract tasks from vault
    server_->Post("/api/extract-tasks", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("vaultPath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'vaultPath' parameter"})", "application/json");
                return;
            }

            std::string vaultPath = requestBody["vaultPath"];
            TaskExtractor extractor;

            // Extract all tasks from vault
            auto tasks = extractor.extractFromVault(vaultPath);

            // Convert to JSON
            json tasksJson = json::array();
            for (const auto& task : tasks) {
                tasksJson.push_back({
                    {"id", task.id},
                    {"title", task.title},
                    {"description", task.description},
                    {"category", task.category},
                    {"dueDate", task.dueDate},
                    {"completed", task.completed},
                    {"sourceFile", task.sourceFile},
                    {"lineNumber", task.lineNumber}
                });
            }

            json response = {
                {"success", true},
                {"count", tasks.size()},
                {"tasks", tasksJson}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::runtime_error& e) {
            res.status = 400;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Extract events from vault
    server_->Post("/api/extract-events", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("vaultPath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'vaultPath' parameter"})", "application/json");
                return;
            }

            std::string vaultPath = requestBody["vaultPath"];
            EventExtractor extractor;

            // Extract all events from vault
            auto events = extractor.extractFromVault(vaultPath);

            // Convert to JSON
            json eventsJson = json::array();
            for (const auto& event : events) {
                eventsJson.push_back({
                    {"id", event.id},
                    {"title", event.title},
                    {"description", event.description},
                    {"category", event.category},
                    {"dateTime", event.dateTime},
                    {"endTime", event.endTime},
                    {"durationMinutes", event.durationMinutes},
                    {"location", event.location},
                    {"sourceFile", event.sourceFile},
                    {"lineNumber", event.lineNumber}
                });
            }

            json response = {
                {"success", true},
                {"count", events.size()},
                {"events", eventsJson}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::runtime_error& e) {
            res.status = 400;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Start file watcher for a vault
    server_->Post("/api/watch/start", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            if (!requestBody.contains("vaultPath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'vaultPath' parameter"})", "application/json");
                return;
            }

            std::string vaultPath = requestBody["vaultPath"];

            // Stop existing watcher if any
            if (fileWatcher_ && fileWatcher_->isRunning()) {
                fileWatcher_->stop();
            }

            // Create new watcher
            fileWatcher_ = std::make_unique<FileWatcher>(vaultPath);

            // Set up callbacks
            fileWatcher_->onFileModified([this, vaultPath](const std::filesystem::path& filePath) {
                std::cout << "[FileWatcher] File modified: " << filePath << std::endl;

                // Re-generate formula collections
                try {
                    FormulaCollectionGenerator generator;
                    generator.generateAll(vaultPath);
                    std::cout << "[FileWatcher] Regenerated formula collections" << std::endl;

                    // Broadcast SSE event
                    if (sseManager_) {
                        sseManager_->broadcast("formula_updated", nlohmann::json{
                            {"action", "regenerated"},
                            {"file", filePath.filename().string()},
                            {"vaultPath", vaultPath}
                        });
                    }
                } catch (const std::exception& e) {
                    std::cerr << "[FileWatcher] Error regenerating: " << e.what() << std::endl;
                }
            });

            fileWatcher_->onFileCreated([this, vaultPath](const std::filesystem::path& filePath) {
                std::cout << "[FileWatcher] File created: " << filePath << std::endl;

                // Re-generate formula collections
                try {
                    FormulaCollectionGenerator generator;
                    generator.generateAll(vaultPath);
                    std::cout << "[FileWatcher] Regenerated formula collections" << std::endl;

                    // Broadcast SSE event
                    if (sseManager_) {
                        sseManager_->broadcast("formula_updated", nlohmann::json{
                            {"action", "created"},
                            {"file", filePath.filename().string()},
                            {"vaultPath", vaultPath}
                        });
                    }
                } catch (const std::exception& e) {
                    std::cerr << "[FileWatcher] Error regenerating: " << e.what() << std::endl;
                }
            });

            fileWatcher_->onFileDeleted([this, vaultPath](const std::filesystem::path& filePath) {
                std::cout << "[FileWatcher] File deleted: " << filePath << std::endl;

                // Re-generate formula collections
                try {
                    FormulaCollectionGenerator generator;
                    generator.generateAll(vaultPath);
                    std::cout << "[FileWatcher] Regenerated formula collections" << std::endl;

                    // Broadcast SSE event
                    if (sseManager_) {
                        sseManager_->broadcast("formula_updated", nlohmann::json{
                            {"action", "deleted"},
                            {"file", filePath.filename().string()},
                            {"vaultPath", vaultPath}
                        });
                    }
                } catch (const std::exception& e) {
                    std::cerr << "[FileWatcher] Error regenerating: " << e.what() << std::endl;
                }
            });

            // Start watching
            fileWatcher_->start();

            json response = {
                {"success", true},
                {"message", "File watcher started"},
                {"vaultPath", vaultPath}
            };

            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Stop file watcher
    server_->Post("/api/watch/stop", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        (void)req; // Suppress unused warning

        addCorsHeaders(res);

        try {
            if (fileWatcher_ && fileWatcher_->isRunning()) {
                fileWatcher_->stop();
                fileWatcher_.reset();

                json response = {
                    {"success", true},
                    {"message", "File watcher stopped"}
                };

                res.set_content(response.dump(), "application/json");
            } else {
                json response = {
                    {"success", false},
                    {"message", "No file watcher is running"}
                };

                res.set_content(response.dump(), "application/json");
            }

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Get file watcher status
    server_->Get("/api/watch/status", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        (void)req; // Suppress unused warning

        addCorsHeaders(res);

        json response = {
            {"running", fileWatcher_ && fileWatcher_->isRunning()}
        };

        res.set_content(response.dump(), "application/json");
    });

    // SSE endpoint for live updates
    server_->Get("/api/events", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning

        std::cout << "[SSE] Client connecting..." << std::endl;

        // Set SSE headers
        res.set_header("Content-Type", "text/event-stream");
        res.set_header("Cache-Control", "no-cache");
        res.set_header("Connection", "keep-alive");
        addCorsHeaders(res);

        // Set chunked transfer encoding for streaming
        res.set_chunked_content_provider(
            "text/event-stream",
            [this](size_t offset, httplib::DataSink& sink) {
                (void)offset; // Suppress unused warning

                if (offset == 0) {
                    // First chunk: register client
                    auto sinkPtr = std::shared_ptr<httplib::DataSink>(&sink, [](httplib::DataSink*){});
                    sseManager_->registerClient(sinkPtr);

                    // Send initial connection message
                    std::string welcome = "event: connected\n";
                    welcome += "data: {\"message\":\"Connected to live updates\"}\n\n";
                    sink.write(welcome.c_str(), welcome.size());

                    std::cout << "[SSE] Client registered. Total: " << sseManager_->getClientCount() << std::endl;
                }

                // Keep connection alive (return true to continue)
                return true;
            },
            [](bool success) {
                (void)success; // Suppress unused warning
                std::cout << "[SSE] Client disconnected" << std::endl;
            }
        );
    });

    // ==================== Google OAuth Endpoints ====================

    // Save OAuth tokens
    server_->Post("/api/auth/google/save-tokens", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            // Validate required fields
            if (!requestBody.contains("access_token") || !requestBody.contains("refresh_token")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing required token fields"})", "application/json");
                return;
            }

            // Create OAuthTokens from request
            OAuthTokens tokens;
            tokens.accessToken = requestBody["access_token"];
            tokens.refreshToken = requestBody["refresh_token"];
            tokens.tokenType = requestBody.value("token_type", "Bearer");
            tokens.expiresIn = requestBody.value("expires_in", 3600);
            tokens.scope = requestBody.value("scope", "");
            tokens.issuedAt = std::chrono::system_clock::now();

            // Save tokens
            bool success = googleAuthManager_->saveTokens(tokens);

            if (success) {
                json response = {
                    {"success", true},
                    {"message", "Tokens saved successfully"}
                };
                res.set_content(response.dump(), "application/json");
            } else {
                res.status = 500;
                json errorResponse = {{"error", "Failed to save tokens"}};
                res.set_content(errorResponse.dump(), "application/json");
            }

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Get authentication status
    server_->Get("/api/auth/google/status", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            bool authenticated = googleAuthManager_->isAuthenticated();
            auto accessToken = googleAuthManager_->getAccessToken();

            json response = {
                {"authenticated", authenticated},
                {"hasToken", accessToken.has_value()}
            };

            // Add token info if available
            if (accessToken.has_value()) {
                auto tokens = googleAuthManager_->loadTokens();
                if (tokens.has_value()) {
                    response["expiresIn"] = tokens->secondsUntilExpiry();
                    response["scope"] = tokens->scope;
                }
            }

            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Get access token
    server_->Get("/api/auth/google/token", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto accessToken = googleAuthManager_->getAccessToken();

            if (accessToken.has_value()) {
                json response = {
                    {"success", true},
                    {"access_token", accessToken.value()}
                };
                res.set_content(response.dump(), "application/json");
            } else {
                res.status = 401;
                json errorResponse = {
                    {"error", "No valid access token available"},
                    {"authenticated", false}
                };
                res.set_content(errorResponse.dump(), "application/json");
            }

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Logout (clear tokens)
    server_->Post("/api/auth/google/logout", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            googleAuthManager_->clearTokens();

            json response = {
                {"success", true},
                {"message", "Logged out successfully"}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // ==================== Google Calendar Endpoints ====================

    // Upload event to Google Calendar
    server_->Post("/api/google/calendar/upload-event", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            // Get access token
            auto accessToken = googleAuthManager_->getAccessToken();
            if (!accessToken.has_value()) {
                res.status = 401;
                res.set_content(R"({"error":"Not authenticated. Please login with Google first."})", "application/json");
                return;
            }

            // Validate event data
            if (!requestBody.contains("id")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing event ID"})", "application/json");
                return;
            }

            // Convert JSON to Event
            Event event;
            event.id = requestBody["id"];
            event.title = requestBody.value("title", "");
            event.description = requestBody.value("description", "");
            event.category = requestBody.value("category", "");
            event.dateTime = requestBody.value("dateTime", "");
            event.endTime = requestBody.value("endTime", "");
            event.durationMinutes = requestBody.value("durationMinutes", 0);
            event.location = requestBody.value("location", "");
            event.sourceFile = requestBody.value("sourceFile", "");
            event.lineNumber = requestBody.value("lineNumber", 0);

            // Create calendar service
            GoogleCalendarService calendarService(accessToken.value());

            // Set timezone if provided
            if (requestBody.contains("timezone")) {
                calendarService.setTimezone(requestBody["timezone"]);
            }

            // Upload event
            auto eventId = calendarService.uploadEvent(event);

            if (eventId.has_value()) {
                json response = {
                    {"success", true},
                    {"googleEventId", eventId.value()},
                    {"message", "Event uploaded successfully"}
                };
                res.set_content(response.dump(), "application/json");
            } else {
                res.status = 500;
                json errorResponse = {{"error", "Failed to upload event to Google Calendar"}};
                res.set_content(errorResponse.dump(), "application/json");
            }

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Upload multiple events to Google Calendar
    server_->Post("/api/google/calendar/upload-events", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            // Get access token
            auto accessToken = googleAuthManager_->getAccessToken();
            if (!accessToken.has_value()) {
                res.status = 401;
                res.set_content(R"({"error":"Not authenticated. Please login with Google first."})", "application/json");
                return;
            }

            // Validate events array
            if (!requestBody.contains("events") || !requestBody["events"].is_array()) {
                res.status = 400;
                res.set_content(R"({"error":"Missing or invalid 'events' array"})", "application/json");
                return;
            }

            // Convert JSON array to vector of Events
            std::vector<Event> events;
            for (const auto& eventJson : requestBody["events"]) {
                Event event;
                event.id = eventJson.value("id", "");
                event.title = eventJson.value("title", "");
                event.description = eventJson.value("description", "");
                event.category = eventJson.value("category", "");
                event.dateTime = eventJson.value("dateTime", "");
                event.endTime = eventJson.value("endTime", "");
                event.durationMinutes = eventJson.value("durationMinutes", 0);
                event.location = eventJson.value("location", "");
                event.sourceFile = eventJson.value("sourceFile", "");
                event.lineNumber = eventJson.value("lineNumber", 0);
                events.push_back(event);
            }

            // Create calendar service
            GoogleCalendarService calendarService(accessToken.value());

            // Set timezone if provided
            if (requestBody.contains("timezone")) {
                calendarService.setTimezone(requestBody["timezone"]);
            }

            // Upload events
            int successCount = calendarService.uploadEvents(events);

            json response = {
                {"success", true},
                {"total", events.size()},
                {"uploaded", successCount},
                {"failed", events.size() - successCount}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Sync vault events to Google Calendar
    server_->Post("/api/google/calendar/sync-vault", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            // Get access token
            auto accessToken = googleAuthManager_->getAccessToken();
            if (!accessToken.has_value()) {
                res.status = 401;
                res.set_content(R"({"error":"Not authenticated. Please login with Google first."})", "application/json");
                return;
            }

            // Validate vault path
            if (!requestBody.contains("vaultPath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'vaultPath' parameter"})", "application/json");
                return;
            }

            std::string vaultPath = requestBody["vaultPath"];

            // Extract events from vault
            EventExtractor extractor;
            auto events = extractor.extractFromVault(vaultPath);

            std::cout << "[GoogleCalendar] Found " << events.size() << " events in vault" << std::endl;

            if (events.empty()) {
                json response = {
                    {"success", true},
                    {"total", 0},
                    {"uploaded", 0},
                    {"message", "No events found in vault"}
                };
                res.set_content(response.dump(), "application/json");
                return;
            }

            // Create calendar service
            GoogleCalendarService calendarService(accessToken.value());

            // Set timezone if provided
            if (requestBody.contains("timezone")) {
                calendarService.setTimezone(requestBody["timezone"]);
            }

            // Upload all events
            int successCount = calendarService.uploadEvents(events);

            json response = {
                {"success", true},
                {"total", events.size()},
                {"uploaded", successCount},
                {"failed", events.size() - successCount}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // ==================== Google Tasks Endpoints ====================

    // Upload task to Google Tasks
    server_->Post("/api/google/tasks/upload-task", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            // Get access token
            auto accessToken = googleAuthManager_->getAccessToken();
            if (!accessToken.has_value()) {
                res.status = 401;
                res.set_content(R"({"error":"Not authenticated. Please login with Google first."})", "application/json");
                return;
            }

            // Validate task data
            if (!requestBody.contains("id")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing task ID"})", "application/json");
                return;
            }

            // Convert JSON to Task
            Task task;
            task.id = requestBody["id"];
            task.title = requestBody.value("title", "");
            task.description = requestBody.value("description", "");
            task.category = requestBody.value("category", "");
            task.dueDate = requestBody.value("dueDate", "");
            task.completed = requestBody.value("completed", false);
            task.sourceFile = requestBody.value("sourceFile", "");
            task.lineNumber = requestBody.value("lineNumber", 0);

            // Create tasks service
            GoogleTasksService tasksService(accessToken.value());

            // Get list ID (default: @default)
            std::string listId = requestBody.value("listId", "@default");

            // Upload task
            auto taskId = tasksService.uploadTask(task, listId);

            if (taskId.has_value()) {
                json response = {
                    {"success", true},
                    {"googleTaskId", taskId.value()},
                    {"message", "Task uploaded successfully"}
                };
                res.set_content(response.dump(), "application/json");
            } else {
                res.status = 500;
                json errorResponse = {{"error", "Failed to upload task to Google Tasks"}};
                res.set_content(errorResponse.dump(), "application/json");
            }

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Upload multiple tasks to Google Tasks
    server_->Post("/api/google/tasks/upload-tasks", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            // Get access token
            auto accessToken = googleAuthManager_->getAccessToken();
            if (!accessToken.has_value()) {
                res.status = 401;
                res.set_content(R"({"error":"Not authenticated. Please login with Google first."})", "application/json");
                return;
            }

            // Validate tasks array
            if (!requestBody.contains("tasks") || !requestBody["tasks"].is_array()) {
                res.status = 400;
                res.set_content(R"({"error":"Missing or invalid 'tasks' array"})", "application/json");
                return;
            }

            // Convert JSON array to vector of Tasks
            std::vector<Task> tasks;
            for (const auto& taskJson : requestBody["tasks"]) {
                Task task;
                task.id = taskJson.value("id", "");
                task.title = taskJson.value("title", "");
                task.description = taskJson.value("description", "");
                task.category = taskJson.value("category", "");
                task.dueDate = taskJson.value("dueDate", "");
                task.completed = taskJson.value("completed", false);
                task.sourceFile = taskJson.value("sourceFile", "");
                task.lineNumber = taskJson.value("lineNumber", 0);
                tasks.push_back(task);
            }

            // Create tasks service
            GoogleTasksService tasksService(accessToken.value());

            // Get list ID (default: @default)
            std::string listId = requestBody.value("listId", "@default");

            // Upload tasks
            int successCount = tasksService.uploadTasks(tasks, listId);

            json response = {
                {"success", true},
                {"total", tasks.size()},
                {"uploaded", successCount},
                {"failed", tasks.size() - successCount}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // Sync vault tasks to Google Tasks
    server_->Post("/api/google/tasks/sync-vault", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;

        addCorsHeaders(res);

        try {
            auto requestBody = json::parse(req.body);

            // Get access token
            auto accessToken = googleAuthManager_->getAccessToken();
            if (!accessToken.has_value()) {
                res.status = 401;
                res.set_content(R"({"error":"Not authenticated. Please login with Google first."})", "application/json");
                return;
            }

            // Validate vault path
            if (!requestBody.contains("vaultPath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'vaultPath' parameter"})", "application/json");
                return;
            }

            std::string vaultPath = requestBody["vaultPath"];

            // Extract tasks from vault
            TaskExtractor extractor;
            auto tasks = extractor.extractFromVault(vaultPath);

            std::cout << "[GoogleTasks] Found " << tasks.size() << " tasks in vault" << std::endl;

            if (tasks.empty()) {
                json response = {
                    {"success", true},
                    {"total", 0},
                    {"uploaded", 0},
                    {"message", "No tasks found in vault"}
                };
                res.set_content(response.dump(), "application/json");
                return;
            }

            // Create tasks service
            GoogleTasksService tasksService(accessToken.value());

            // Get list ID (default: @default)
            std::string listId = requestBody.value("listId", "@default");

            // Upload all tasks
            int successCount = tasksService.uploadTasks(tasks, listId);

            json response = {
                {"success", true},
                {"total", tasks.size()},
                {"uploaded", successCount},
                {"failed", tasks.size() - successCount}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // ========== Sync Endpoints ==========

    // POST /api/sync/tasks - Sync local tasks with Google Tasks
    server_->Post("/api/sync/tasks", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            // Check authentication
            auto accessToken = googleAuthManager_->getAccessToken();
            if (!accessToken.has_value()) {
                res.status = 401;
                json errorResponse = {{"error", "Not authenticated with Google"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Parse request body
            json requestBody = json::parse(req.body);
            std::string vaultPath = requestBody.value("vaultPath", "");

            if (vaultPath.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "vaultPath is required"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            std::string listId = requestBody.value("listId", "@default");

            // Extract tasks from vault
            TaskExtractor extractor;
            auto tasks = extractor.extractFromVault(vaultPath);

            GoogleTasksService tasksService(accessToken.value());

            int uploaded = 0;
            int updated = 0;
            int skipped = 0;

            for (const auto& task : tasks) {
                // Compute content hash
                std::string content = task.title + task.description + task.dueDate + std::to_string(task.completed);
                std::string contentHash = computeContentHash(content);

                // Check sync state
                auto syncEntry = syncStateManager_->getEntry(task.id);

                if (!syncEntry.has_value()) {
                    // New task - upload
                    auto remoteId = tasksService.uploadTask(task, listId);
                    if (remoteId.has_value()) {
                        SyncStateEntry entry;
                        entry.localId = task.id;
                        entry.remoteId = remoteId.value();
                        entry.itemType = "task";
                        entry.lastSyncedHash = contentHash;
                        entry.lastSyncTimestamp = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
                        entry.isPendingUpload = false;
                        entry.isPendingDelete = false;
                        syncStateManager_->upsertEntry(entry);
                        uploaded++;
                    }
                } else if (syncStateManager_->hasChanged(task.id, contentHash)) {
                    // Task changed - update
                    auto remoteId = tasksService.uploadTask(task, listId);
                    if (remoteId.has_value()) {
                        SyncStateEntry entry = syncEntry.value();
                        entry.lastSyncedHash = contentHash;
                        entry.lastSyncTimestamp = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
                        entry.isPendingUpload = false;
                        syncStateManager_->upsertEntry(entry);
                        updated++;
                    }
                } else {
                    // No changes - skip
                    skipped++;
                }
            }

            json response = {
                {"success", true},
                {"uploaded", uploaded},
                {"updated", updated},
                {"skipped", skipped},
                {"total", tasks.size()}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // POST /api/sync/events - Sync local events with Google Calendar
    server_->Post("/api/sync/events", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            // Check authentication
            auto accessToken = googleAuthManager_->getAccessToken();
            if (!accessToken.has_value()) {
                res.status = 401;
                json errorResponse = {{"error", "Not authenticated with Google"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Parse request body
            json requestBody = json::parse(req.body);
            std::string vaultPath = requestBody.value("vaultPath", "");

            if (vaultPath.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "vaultPath is required"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            std::string calendarId = requestBody.value("calendarId", "primary");

            // Extract events from vault
            EventExtractor extractor;
            auto events = extractor.extractFromVault(vaultPath);

            GoogleCalendarService calendarService(accessToken.value());

            int uploaded = 0;
            int updated = 0;
            int skipped = 0;

            for (const auto& event : events) {
                // Compute content hash
                std::string content = event.title + event.dateTime + event.location + std::to_string(event.durationMinutes);
                std::string contentHash = computeContentHash(content);

                // Check sync state
                auto syncEntry = syncStateManager_->getEntry(event.id);

                if (!syncEntry.has_value()) {
                    // New event - upload
                    auto remoteId = calendarService.uploadEvent(event, calendarId);
                    if (remoteId.has_value()) {
                        SyncStateEntry entry;
                        entry.localId = event.id;
                        entry.remoteId = remoteId.value();
                        entry.itemType = "event";
                        entry.lastSyncedHash = contentHash;
                        entry.lastSyncTimestamp = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
                        entry.isPendingUpload = false;
                        entry.isPendingDelete = false;
                        syncStateManager_->upsertEntry(entry);
                        uploaded++;
                    }
                } else if (syncStateManager_->hasChanged(event.id, contentHash)) {
                    // Event changed - update
                    auto remoteId = calendarService.uploadEvent(event, calendarId);
                    if (remoteId.has_value()) {
                        SyncStateEntry entry = syncEntry.value();
                        entry.lastSyncedHash = contentHash;
                        entry.lastSyncTimestamp = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
                        entry.isPendingUpload = false;
                        syncStateManager_->upsertEntry(entry);
                        updated++;
                    }
                } else {
                    // No changes - skip
                    skipped++;
                }
            }

            json response = {
                {"success", true},
                {"uploaded", uploaded},
                {"updated", updated},
                {"skipped", skipped},
                {"total", events.size()}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // GET /api/sync/status - Get synchronization status
    server_->Get("/api/sync/status", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            size_t totalSynced = syncStateManager_->size();
            auto taskEntries = syncStateManager_->getEntriesByType("task");
            auto eventEntries = syncStateManager_->getEntriesByType("event");
            auto pendingUploads = syncStateManager_->getPendingUploads();
            auto pendingDeletes = syncStateManager_->getPendingDeletes();

            json response = {
                {"success", true},
                {"totalSynced", totalSynced},
                {"tasks", taskEntries.size()},
                {"events", eventEntries.size()},
                {"pendingUploads", pendingUploads.size()},
                {"pendingDeletes", pendingDeletes.size()}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // POST /api/sync/clear - Clear all sync state
    server_->Post("/api/sync/clear", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            syncStateManager_->clear();

            json response = {
                {"success", true},
                {"message", "Sync state cleared"}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // GET /api/formula-collections - List existing formula collections in vault
    server_->Get("/api/formula-collections", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req;
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                json response = json::array();
                res.set_content(response.dump(), "application/json");
                return;
            }

            const auto& vault = vaults[0];
            json collections = json::array();

            // Find all Formelsammlung_*.md files in vault root
            for (const auto& entry : std::filesystem::directory_iterator(vault.path)) {
                if (entry.is_regular_file()) {
                    std::string filename = entry.path().filename().string();
                    if (filename.rfind("Formelsammlung_", 0) == 0 && filename.length() > 3 &&
                        filename.substr(filename.length() - 3) == ".md") {
                        std::string name = filename.substr(0, filename.length() - 3);
                        collections.push_back({
                            {"name", name},
                            {"path", entry.path().string()}
                        });
                    }
                }
            }

            res.set_content(collections.dump(), "application/json");

        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // POST /api/formula-collections/create - Create or append to formula collection
    server_->Post("/api/formula-collections/create", [this](const httplib::Request& req, httplib::Response& res) {
        using json = nlohmann::json;
        addCorsHeaders(res);

        try {
            json requestBody = json::parse(req.body);

            // Get vault
            auto vaults = vaultManager_->listVaults();
            if (vaults.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No vault configured"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }
            const auto& vault = vaults[0];

            // Parse request
            std::string name = requestBody.value("name", "");
            std::string appendTo = requestBody.value("appendTo", "");
            std::vector<std::string> formulaIds;

            if (requestBody.contains("formulaIds") && requestBody["formulaIds"].is_array()) {
                for (const auto& id : requestBody["formulaIds"]) {
                    formulaIds.push_back(id.get<std::string>());
                }
            }

            // Get module name from request body
            std::string moduleName = requestBody.value("module", "");

            // Determine output path
            std::filesystem::path outputPath;
            bool appending = !appendTo.empty();

            if (appending) {
                outputPath = appendTo;
            } else {
                if (name.empty()) {
                    res.status = 400;
                    json errorResponse = {{"error", "Name required for new collection"}};
                    res.set_content(errorResponse.dump(), "application/json");
                    return;
                }

                // Ensure .md extension
                if (name.length() < 3 || name.substr(name.length() - 3) != ".md") {
                    name += ".md";
                }

                // Save to /Modul/Formelsammlung/ directory
                if (!moduleName.empty()) {
                    std::filesystem::path formelsammlungDir = vault.path / moduleName / "Formelsammlung";
                    // Create directory if it doesn't exist
                    if (!std::filesystem::exists(formelsammlungDir)) {
                        std::filesystem::create_directories(formelsammlungDir);
                    }
                    outputPath = formelsammlungDir / name;
                } else {
                    // Fallback: save directly in vault root
                    outputPath = vault.path / name;
                }
            }

            // Collect formulas filtered by module (matching the frontend's view)
            FileScanner scanner;
            auto files = scanner.scanVault(vault.path);

            MarkdownParser parser;
            ContentBlockExtractor extractor;

            std::vector<ContentBlock> allFormulas;
            for (const auto& file : files) {
                // Only include files from the specified module (same filter as /api/modules/{module}/formulas)
                if (!moduleName.empty() && file.module != moduleName) {
                    continue;
                }

                try {
                    auto doc = parser.parse(vault.path / file.path);
                    auto blocks = extractor.extract(doc, file.path.string());

                    for (const auto& block : blocks) {
                        if (block.type == BlockType::FORMULA) {
                            allFormulas.push_back(block);
                        }
                    }
                } catch (...) {
                    // Skip files that can't be parsed
                }
            }

            // Filter to selected formulas by ID (index)
            std::vector<ContentBlock> selectedFormulas;
            for (const auto& idStr : formulaIds) {
                try {
                    size_t idx = std::stoul(idStr);
                    if (idx < allFormulas.size()) {
                        selectedFormulas.push_back(allFormulas[idx]);
                    }
                } catch (...) {
                    // Invalid ID, skip
                }
            }

            if (selectedFormulas.empty()) {
                res.status = 400;
                json errorResponse = {{"error", "No valid formulas selected"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            // Write or append to file
            std::ofstream outFile;
            if (appending) {
                outFile.open(outputPath, std::ios::app);
                outFile << "\n---\n\n";
                outFile << "## Hinzugefügt: " << getCurrentTimestamp() << "\n\n";
            } else {
                outFile.open(outputPath);
                std::string collectionName = outputPath.stem().string();
                outFile << "# " << collectionName << "\n\n";
                outFile << "Auto-generiert am " << getCurrentTimestamp() << "\n\n";
                outFile << "---\n\n";
            }

            if (!outFile.is_open()) {
                res.status = 500;
                json errorResponse = {{"error", "Failed to open output file"}};
                res.set_content(errorResponse.dump(), "application/json");
                return;
            }

            int count = 1;
            for (const auto& formula : selectedFormulas) {
                outFile << "## Formel " << count++ << "\n\n";
                outFile << formula.content << "\n\n";
                outFile << "*Quelle: [[" << formula.sourceFile << "]]*\n\n";
                outFile << "---\n\n";
            }

            outFile.close();

            json response = {
                {"path", outputPath.string()},
                {"formulaCount", selectedFormulas.size()}
            };
            res.set_content(response.dump(), "application/json");

        } catch (const json::exception& e) {
            res.status = 400;
            json errorResponse = {{"error", std::string("Invalid JSON: ") + e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        } catch (const std::exception& e) {
            res.status = 500;
            json errorResponse = {{"error", e.what()}};
            res.set_content(errorResponse.dump(), "application/json");
        }
    });

    // OPTIONS handler for CORS preflight
    server_->Options(".*", [this](const httplib::Request& req, httplib::Response& res) {
        (void)req; // Suppress unused warning

        addCorsHeaders(res);
        res.status = 204; // No Content
    });

    // Set error handler
    server_->set_error_handler([](const httplib::Request& req, httplib::Response& res) {
        std::cerr << "HTTP Error: " << res.status << " for " << req.path << std::endl;

        res.set_content(
            R"({"error":")" + std::to_string(res.status) + R"("})",
            "application/json"
        );
    });

    // Set logger
    server_->set_logger([](const httplib::Request& req, const httplib::Response& res) {
        std::cout << "[HTTP] " << req.method << " " << req.path
                  << " -> " << res.status << std::endl;
    });
}

void IPCServer::addCorsHeaders(httplib::Response& res) {
    // Allow requests from Electron frontend
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type, Authorization");
    res.set_header("Access-Control-Max-Age", "3600");
}

bool IPCServer::start() {
    if (running_) {
        std::cerr << "Server is already running!" << std::endl;
        return false;
    }

    std::cout << "Starting HTTP server on port " << port_ << "..." << std::endl;

    running_ = true;

    // This is a blocking call
    bool success = server_->listen("localhost", port_);

    running_ = false;

    if (!success) {
        std::cerr << "Failed to start server on port " << port_ << std::endl;
    }

    return success;
}

void IPCServer::stop() {
    if (running_ && server_) {
        std::cout << "Stopping HTTP server..." << std::endl;
        server_->stop();
        running_ = false;
    }
}

bool IPCServer::isRunning() const {
    return running_;
}

int IPCServer::getPort() const {
    return port_;
}

} // namespace studycenter
