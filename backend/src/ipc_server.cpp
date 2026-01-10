#include "ipc_server.h"
#include <httplib.h>
#include <iostream>

namespace studycenter {

IPCServer::IPCServer(int port)
    : port_(port)
    , server_(std::make_unique<httplib::Server>())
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
