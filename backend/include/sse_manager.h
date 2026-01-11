#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <memory>
#include <nlohmann/json.hpp>

namespace httplib {
    class DataSink;
}

namespace studycenter {

/**
 * @brief Server-Sent Events (SSE) manager for live updates
 *
 * Manages SSE connections and broadcasts events to connected clients.
 * Used for real-time updates when files change in the vault.
 */
class SSEManager {
public:
    SSEManager() = default;
    ~SSEManager() = default;

    // Delete copy constructor/assignment
    SSEManager(const SSEManager&) = delete;
    SSEManager& operator=(const SSEManager&) = delete;

    /**
     * @brief Register a new SSE client
     *
     * @param sink Data sink for sending events
     */
    void registerClient(std::shared_ptr<httplib::DataSink> sink);

    /**
     * @brief Unregister a client
     *
     * @param sink Data sink to remove
     */
    void unregisterClient(std::shared_ptr<httplib::DataSink> sink);

    /**
     * @brief Broadcast an event to all connected clients
     *
     * @param eventType Type of event (e.g., "formula_updated", "file_changed")
     * @param data JSON data to send with the event
     */
    void broadcast(const std::string& eventType, const nlohmann::json& data);

    /**
     * @brief Get number of connected clients
     */
    size_t getClientCount() const;

private:
    /**
     * @brief Format SSE message
     *
     * @param eventType Event type
     * @param data JSON data
     * @return Formatted SSE message string
     */
    std::string formatSSEMessage(const std::string& eventType, const nlohmann::json& data) const;

    std::vector<std::shared_ptr<httplib::DataSink>> clients_;
    mutable std::mutex clientsMutex_;
};

} // namespace studycenter
