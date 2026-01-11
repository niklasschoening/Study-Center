#include "sync_state_manager.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <ctime>
#include <openssl/sha.h>

namespace studycenter {

// ==================== SyncStateEntry Implementation ====================

nlohmann::json SyncStateEntry::toJson() const {
    return nlohmann::json{
        {"localId", localId},
        {"remoteId", remoteId},
        {"itemType", itemType},
        {"lastSyncedHash", lastSyncedHash},
        {"lastSyncTimestamp", lastSyncTimestamp},
        {"isPendingUpload", isPendingUpload},
        {"isPendingDelete", isPendingDelete}
    };
}

SyncStateEntry SyncStateEntry::fromJson(const nlohmann::json& j) {
    SyncStateEntry entry;
    entry.localId = j.value("localId", "");
    entry.remoteId = j.value("remoteId", "");
    entry.itemType = j.value("itemType", "");
    entry.lastSyncedHash = j.value("lastSyncedHash", "");
    entry.lastSyncTimestamp = j.value("lastSyncTimestamp", 0);
    entry.isPendingUpload = j.value("isPendingUpload", false);
    entry.isPendingDelete = j.value("isPendingDelete", false);
    return entry;
}

// ==================== SyncStateManager Implementation ====================

SyncStateManager::SyncStateManager() {
    load();
}

SyncStateManager::~SyncStateManager() {
    save();
}

void SyncStateManager::upsertEntry(const SyncStateEntry& entry) {
    std::lock_guard<std::mutex> lock(mutex_);

    // Remove old remote mapping if it exists
    auto oldEntry = entries_.find(entry.localId);
    if (oldEntry != entries_.end()) {
        remoteToLocalMap_.erase(oldEntry->second.remoteId);
    }

    // Add new entry
    entries_[entry.localId] = entry;
    remoteToLocalMap_[entry.remoteId] = entry.localId;

    save();
}

std::optional<SyncStateEntry> SyncStateManager::getEntry(const std::string& localId) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(localId);
    if (it != entries_.end()) {
        return it->second;
    }
    return std::nullopt;
}

std::optional<SyncStateEntry> SyncStateManager::getEntryByRemoteId(const std::string& remoteId) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = remoteToLocalMap_.find(remoteId);
    if (it != remoteToLocalMap_.end()) {
        const std::string& localId = it->second;
        auto entryIt = entries_.find(localId);
        if (entryIt != entries_.end()) {
            return entryIt->second;
        }
    }
    return std::nullopt;
}

void SyncStateManager::markPendingUpload(const std::string& localId) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(localId);
    if (it != entries_.end()) {
        it->second.isPendingUpload = true;
        save();
    }
}

void SyncStateManager::markPendingDelete(const std::string& localId) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(localId);
    if (it != entries_.end()) {
        it->second.isPendingDelete = true;
        save();
    }
}

void SyncStateManager::removeEntry(const std::string& localId) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(localId);
    if (it != entries_.end()) {
        remoteToLocalMap_.erase(it->second.remoteId);
        entries_.erase(it);
        save();
    }
}

std::vector<SyncStateEntry> SyncStateManager::getEntriesByType(const std::string& itemType) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<SyncStateEntry> result;
    for (const auto& [localId, entry] : entries_) {
        if (entry.itemType == itemType) {
            result.push_back(entry);
        }
    }
    return result;
}

std::vector<SyncStateEntry> SyncStateManager::getPendingUploads() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<SyncStateEntry> result;
    for (const auto& [localId, entry] : entries_) {
        if (entry.isPendingUpload) {
            result.push_back(entry);
        }
    }
    return result;
}

std::vector<SyncStateEntry> SyncStateManager::getPendingDeletes() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<SyncStateEntry> result;
    for (const auto& [localId, entry] : entries_) {
        if (entry.isPendingDelete) {
            result.push_back(entry);
        }
    }
    return result;
}

bool SyncStateManager::isSynced(const std::string& localId) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(localId);
    return it != entries_.end() && !it->second.remoteId.empty();
}

bool SyncStateManager::hasChanged(const std::string& localId, const std::string& currentHash) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(localId);
    if (it == entries_.end()) {
        return true; // New item, consider it changed
    }

    return it->second.lastSyncedHash != currentHash;
}

void SyncStateManager::clear() {
    std::lock_guard<std::mutex> lock(mutex_);

    entries_.clear();
    remoteToLocalMap_.clear();
    save();
}

size_t SyncStateManager::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.size();
}

void SyncStateManager::save() {
    try {
        nlohmann::json j = nlohmann::json::array();

        for (const auto& [localId, entry] : entries_) {
            j.push_back(entry.toJson());
        }

        std::string configPath = getConfigPath();

        // Create directory if it doesn't exist
        std::filesystem::path dirPath = std::filesystem::path(configPath).parent_path();
        if (!std::filesystem::exists(dirPath)) {
            std::filesystem::create_directories(dirPath);
        }

        // Write to file
        std::ofstream file(configPath);
        if (file.is_open()) {
            file << j.dump(2); // Pretty print with 2 spaces
            file.close();
            std::cout << "[SyncStateManager] Saved " << entries_.size() << " entries to " << configPath << std::endl;
        } else {
            std::cerr << "[SyncStateManager] Failed to open file for writing: " << configPath << std::endl;
        }

    } catch (const std::exception& e) {
        std::cerr << "[SyncStateManager] Error saving state: " << e.what() << std::endl;
    }
}

void SyncStateManager::load() {
    try {
        std::string configPath = getConfigPath();

        if (!std::filesystem::exists(configPath)) {
            std::cout << "[SyncStateManager] No existing sync state found, starting fresh" << std::endl;
            return;
        }

        std::ifstream file(configPath);
        if (!file.is_open()) {
            std::cerr << "[SyncStateManager] Failed to open file for reading: " << configPath << std::endl;
            return;
        }

        nlohmann::json j;
        file >> j;
        file.close();

        if (!j.is_array()) {
            std::cerr << "[SyncStateManager] Invalid sync state format" << std::endl;
            return;
        }

        for (const auto& entryJson : j) {
            SyncStateEntry entry = SyncStateEntry::fromJson(entryJson);
            entries_[entry.localId] = entry;
            remoteToLocalMap_[entry.remoteId] = entry.localId;
        }

        std::cout << "[SyncStateManager] Loaded " << entries_.size() << " entries from " << configPath << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "[SyncStateManager] Error loading state: " << e.what() << std::endl;
    }
}

std::string SyncStateManager::getConfigPath() const {
    std::string homeDir = getHomeDirectory();
    return homeDir + "/.studycenter/sync_state.json";
}

std::string SyncStateManager::getHomeDirectory() const {
#ifdef _WIN32
    const char* homeDrive = std::getenv("HOMEDRIVE");
    const char* homePath = std::getenv("HOMEPATH");
    if (homeDrive && homePath) {
        return std::string(homeDrive) + std::string(homePath);
    }
    return "C:\\";
#else
    const char* home = std::getenv("HOME");
    return home ? std::string(home) : "/tmp";
#endif
}

// ==================== Hash Computation ====================

std::string computeContentHash(const std::string& content) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(content.c_str()), content.length(), hash);

    std::ostringstream oss;
    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
        oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(hash[i]);
    }

    return oss.str();
}

} // namespace studycenter
