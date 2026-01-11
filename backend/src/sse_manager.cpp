#include "sse_manager.h"
#include <httplib.h>
#include <iostream>
#include <algorithm>

namespace studycenter {

void SSEManager::registerClient(std::shared_ptr<httplib::DataSink> sink) {
    std::lock_guard<std::mutex> lock(clientsMutex_);
    clients_.push_back(sink);

    std::cout << "[SSE] Client connected. Total clients: " << clients_.size() << std::endl;
}

void SSEManager::unregisterClient(std::shared_ptr<httplib::DataSink> sink) {
    std::lock_guard<std::mutex> lock(clientsMutex_);

    clients_.erase(
        std::remove(clients_.begin(), clients_.end(), sink),
        clients_.end()
    );

    std::cout << "[SSE] Client disconnected. Total clients: " << clients_.size() << std::endl;
}

void SSEManager::broadcast(const std::string& eventType, const nlohmann::json& data) {
    std::lock_guard<std::mutex> lock(clientsMutex_);

    if (clients_.empty()) {
        return;
    }

    std::string message = formatSSEMessage(eventType, data);

    std::cout << "[SSE] Broadcasting " << eventType << " to " << clients_.size() << " clients" << std::endl;

    // Send to all connected clients
    auto it = clients_.begin();
    while (it != clients_.end()) {
        auto& sink = *it;

        if (sink && sink->is_writable()) {
            bool success = sink->write(message.c_str(), message.size());

            if (success) {
                ++it;
            } else {
                // Client disconnected, remove it
                std::cout << "[SSE] Client disconnected (write failed)" << std::endl;
                it = clients_.erase(it);
            }
        } else {
            // Client no longer writable, remove it
            std::cout << "[SSE] Client disconnected (not writable)" << std::endl;
            it = clients_.erase(it);
        }
    }
}

size_t SSEManager::getClientCount() const {
    std::lock_guard<std::mutex> lock(clientsMutex_);
    return clients_.size();
}

std::string SSEManager::formatSSEMessage(const std::string& eventType, const nlohmann::json& data) const {
    // SSE message format:
    // event: <eventType>
    // data: <jsonData>
    // \n\n

    nlohmann::json message = {
        {"type", eventType},
        {"data", data},
        {"timestamp", std::time(nullptr)}
    };

    std::string result;
    result += "event: " + eventType + "\n";
    result += "data: " + message.dump() + "\n";
    result += "\n";

    return result;
}

} // namespace studycenter
