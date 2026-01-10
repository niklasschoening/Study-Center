#include "ipc_server.h"
#include <iostream>
#include <string>
#include <csignal>
#include <memory>

/**
 * Study-Center Backend
 * Main entry point for the C++ backend server
 */

// Global server instance for signal handling
std::unique_ptr<studycenter::IPCServer> g_server;

/**
 * Signal handler for graceful shutdown
 */
void signalHandler(int signum) {
    std::cout << "\nReceived signal " << signum << ", shutting down..." << std::endl;

    if (g_server) {
        g_server->stop();
    }

    exit(signum);
}

int main(int argc, char* argv[]) {
    // Suppress unused parameter warnings
    (void)argc;
    (void)argv;

    std::cout << "========================================" << std::endl;
    std::cout << "  Study-Center Backend v1.0.0" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Platform: ";

#ifdef _WIN32
    std::cout << "Windows" << std::endl;
#elif __APPLE__
    std::cout << "macOS" << std::endl;
#elif __linux__
    std::cout << "Linux" << std::endl;
#else
    std::cout << "Unknown" << std::endl;
#endif

    std::cout << std::endl;

    // Setup signal handlers for graceful shutdown
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    // Create and start HTTP server
    std::cout << "Initializing HTTP server..." << std::endl;
    g_server = std::make_unique<studycenter::IPCServer>(8765);

    std::cout << "Server ready at http://localhost:8765" << std::endl;
    std::cout << "Endpoints:" << std::endl;
    std::cout << "  - GET  /health      -> Health check" << std::endl;
    std::cout << "  - GET  /api/ping    -> Test endpoint" << std::endl;
    std::cout << std::endl;
    std::cout << "Press Ctrl+C to stop the server." << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    // Start server (blocking call)
    bool success = g_server->start();

    if (!success) {
        std::cerr << "Failed to start server!" << std::endl;
        return 1;
    }

    std::cout << "Server stopped." << std::endl;
    return 0;
}
