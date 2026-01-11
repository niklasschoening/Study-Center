#pragma once

#include <string>
#include <functional>
#include <memory>

// Forward declarations
namespace httplib {
    class Server;
    struct Request;
    struct Response;
}

namespace studycenter {

class VaultManager;
class FileWatcher;
class SSEManager;
class GoogleAuthManager;
class SyncStateManager;

/**
 * @brief IPC Server using HTTP for communication with Electron frontend
 *
 * Provides RESTful API endpoints for the frontend to communicate with
 * the C++ backend. Uses cpp-httplib for HTTP server functionality.
 */
class IPCServer {
public:
    using RequestHandler = std::function<void(const httplib::Request&, httplib::Response&)>;

    /**
     * @brief Construct IPC Server
     * @param port Port number to listen on (default: 8765)
     */
    explicit IPCServer(int port = 8765);

    /**
     * @brief Destructor - stops server if running
     */
    ~IPCServer();

    // Delete copy constructor and assignment
    IPCServer(const IPCServer&) = delete;
    IPCServer& operator=(const IPCServer&) = delete;

    /**
     * @brief Start the HTTP server
     *
     * This is a blocking call that will run until stop() is called
     * or the server encounters an error.
     *
     * @return true if server started successfully, false otherwise
     */
    bool start();

    /**
     * @brief Stop the HTTP server
     */
    void stop();

    /**
     * @brief Check if server is currently running
     */
    bool isRunning() const;

    /**
     * @brief Get the port number
     */
    int getPort() const;

private:
    /**
     * @brief Setup default routes and CORS
     */
    void setupRoutes();

    /**
     * @brief Add CORS headers to response
     */
    void addCorsHeaders(httplib::Response& res);

    int port_;
    std::unique_ptr<httplib::Server> server_;
    std::unique_ptr<VaultManager> vaultManager_;
    std::unique_ptr<FileWatcher> fileWatcher_;
    std::unique_ptr<SSEManager> sseManager_;
    std::unique_ptr<GoogleAuthManager> googleAuthManager_;
    std::unique_ptr<SyncStateManager> syncStateManager_;
    bool running_;
};

} // namespace studycenter
