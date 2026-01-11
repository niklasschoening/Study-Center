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

namespace studycenter {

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

            if (!requestBody.contains("vaultPath")) {
                res.status = 400;
                res.set_content(R"({"error":"Missing 'vaultPath' parameter"})", "application/json");
                return;
            }

            std::string vaultPath = requestBody["vaultPath"];
            FormulaCollectionGenerator generator;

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
