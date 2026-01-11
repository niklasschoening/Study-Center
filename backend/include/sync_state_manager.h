#pragma once

#include <string>
#include <unordered_map>
#include <optional>
#include <vector>
#include <chrono>
#include <mutex>
#include <nlohmann/json.hpp>

namespace studycenter {

/**
 * @brief Sync state entry for a single item
 *
 * Tracks the relationship between a local item and its remote Google counterpart.
 */
struct SyncStateEntry {
    std::string localId;           // Local task/event ID
    std::string remoteId;          // Google Task/Calendar event ID
    std::string itemType;          // "task" or "event"
    std::string lastSyncedHash;    // Hash of content at last sync
    int64_t lastSyncTimestamp;     // Unix timestamp of last sync
    bool isPendingUpload;          // True if local changes need upload
    bool isPendingDelete;          // True if item was deleted locally

    nlohmann::json toJson() const;
    static SyncStateEntry fromJson(const nlohmann::json& j);
};

/**
 * @brief Manages synchronization state between local and remote items
 *
 * Tracks which local tasks/events have been synced to Google services,
 * detects changes, and manages bidirectional sync state.
 */
class SyncStateManager {
public:
    /**
     * @brief Construct sync state manager
     *
     * Loads existing state from ~/.studycenter/sync_state.json
     */
    SyncStateManager();

    ~SyncStateManager();

    // Delete copy constructor/assignment
    SyncStateManager(const SyncStateManager&) = delete;
    SyncStateManager& operator=(const SyncStateManager&) = delete;

    /**
     * @brief Add or update a sync state entry
     *
     * @param entry Sync state entry to add/update
     */
    void upsertEntry(const SyncStateEntry& entry);

    /**
     * @brief Get sync state for a local item
     *
     * @param localId Local task/event ID
     * @return Optional sync state entry (empty if not found)
     */
    std::optional<SyncStateEntry> getEntry(const std::string& localId) const;

    /**
     * @brief Get sync state by remote ID
     *
     * @param remoteId Google Task/Calendar event ID
     * @return Optional sync state entry (empty if not found)
     */
    std::optional<SyncStateEntry> getEntryByRemoteId(const std::string& remoteId) const;

    /**
     * @brief Mark item as pending upload
     *
     * @param localId Local task/event ID
     */
    void markPendingUpload(const std::string& localId);

    /**
     * @brief Mark item as pending delete
     *
     * @param localId Local task/event ID
     */
    void markPendingDelete(const std::string& localId);

    /**
     * @brief Remove sync state entry
     *
     * @param localId Local task/event ID
     */
    void removeEntry(const std::string& localId);

    /**
     * @brief Get all entries of a specific type
     *
     * @param itemType "task" or "event"
     * @return Vector of sync state entries
     */
    std::vector<SyncStateEntry> getEntriesByType(const std::string& itemType) const;

    /**
     * @brief Get all entries pending upload
     *
     * @return Vector of sync state entries
     */
    std::vector<SyncStateEntry> getPendingUploads() const;

    /**
     * @brief Get all entries pending delete
     *
     * @return Vector of sync state entries
     */
    std::vector<SyncStateEntry> getPendingDeletes() const;

    /**
     * @brief Check if local item has been synced
     *
     * @param localId Local task/event ID
     * @return true if synced to remote
     */
    bool isSynced(const std::string& localId) const;

    /**
     * @brief Check if content has changed since last sync
     *
     * @param localId Local task/event ID
     * @param currentHash Current content hash
     * @return true if content has changed
     */
    bool hasChanged(const std::string& localId, const std::string& currentHash) const;

    /**
     * @brief Clear all sync state
     */
    void clear();

    /**
     * @brief Get total number of synced items
     *
     * @return Number of entries
     */
    size_t size() const;

    /**
     * @brief Save state to disk
     */
    void save();

private:
    /**
     * @brief Load state from disk
     */
    void load();

    /**
     * @brief Get config file path
     *
     * @return Path to sync_state.json
     */
    std::string getConfigPath() const;

    /**
     * @brief Get home directory path (cross-platform)
     *
     * @return Home directory path
     */
    std::string getHomeDirectory() const;

    // State storage: localId -> SyncStateEntry
    std::unordered_map<std::string, SyncStateEntry> entries_;

    // Reverse lookup: remoteId -> localId
    std::unordered_map<std::string, std::string> remoteToLocalMap_;

    mutable std::mutex mutex_;
};

/**
 * @brief Compute SHA-256 hash of content
 *
 * @param content Content to hash
 * @return Hex string of hash
 */
std::string computeContentHash(const std::string& content);

} // namespace studycenter
