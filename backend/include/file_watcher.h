#pragma once

#include <string>
#include <filesystem>
#include <functional>
#include <map>
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>

namespace studycenter {

/**
 * @brief File change event types
 */
enum class FileChangeType {
    CREATED,
    MODIFIED,
    DELETED
};

/**
 * @brief File change event
 */
struct FileChangeEvent {
    std::filesystem::path filePath;
    FileChangeType type;
    std::chrono::system_clock::time_point timestamp;
};

/**
 * @brief Cross-platform file watcher using polling
 *
 * Watches a directory for file changes (create, modify, delete)
 * Uses polling mechanism with configurable interval.
 * Includes debouncing to avoid processing rapid changes.
 */
class FileWatcher {
public:
    /**
     * @brief Constructor
     *
     * @param watchPath Path to watch
     * @param pollIntervalMs Polling interval in milliseconds (default: 1000ms)
     * @param debounceMs Debounce time in milliseconds (default: 500ms)
     */
    FileWatcher(
        const std::filesystem::path& watchPath,
        int pollIntervalMs = 1000,
        int debounceMs = 500
    );

    ~FileWatcher();

    // Delete copy constructor/assignment
    FileWatcher(const FileWatcher&) = delete;
    FileWatcher& operator=(const FileWatcher&) = delete;

    /**
     * @brief Start watching for file changes
     */
    void start();

    /**
     * @brief Stop watching
     */
    void stop();

    /**
     * @brief Check if watcher is running
     */
    bool isRunning() const { return running_; }

    /**
     * @brief Set callback for file created events
     *
     * @param callback Function to call when file is created
     */
    void onFileCreated(std::function<void(const std::filesystem::path&)> callback);

    /**
     * @brief Set callback for file modified events
     *
     * @param callback Function to call when file is modified
     */
    void onFileModified(std::function<void(const std::filesystem::path&)> callback);

    /**
     * @brief Set callback for file deleted events
     *
     * @param callback Function to call when file is deleted
     */
    void onFileDeleted(std::function<void(const std::filesystem::path&)> callback);

private:
    /**
     * @brief File metadata for tracking changes
     */
    struct FileMetadata {
        std::filesystem::file_time_type lastWriteTime;
        uintmax_t size;
        bool exists;
    };

    /**
     * @brief Debounced event
     */
    struct DebouncedEvent {
        FileChangeEvent event;
        std::chrono::system_clock::time_point lastSeenTime;
        bool processed;
    };

    /**
     * @brief Watch loop (runs in separate thread)
     */
    void watchLoop();

    /**
     * @brief Scan directory and detect changes
     */
    void scanDirectory();

    /**
     * @brief Process debounced events
     */
    void processDebouncedEvents();

    /**
     * @brief Check if file should be watched (.md files only)
     */
    bool shouldWatch(const std::filesystem::path& path) const;

    /**
     * @brief Get file metadata
     */
    FileMetadata getFileMetadata(const std::filesystem::path& path) const;

    std::filesystem::path watchPath_;
    int pollIntervalMs_;
    int debounceMs_;

    std::atomic<bool> running_;
    std::thread watchThread_;

    // File state tracking
    std::map<std::filesystem::path, FileMetadata> fileStates_;
    std::mutex fileStatesMutex_;

    // Debounced events
    std::map<std::filesystem::path, DebouncedEvent> debouncedEvents_;
    std::mutex debouncedEventsMutex_;

    // Callbacks
    std::function<void(const std::filesystem::path&)> onCreatedCallback_;
    std::function<void(const std::filesystem::path&)> onModifiedCallback_;
    std::function<void(const std::filesystem::path&)> onDeletedCallback_;
    std::mutex callbacksMutex_;
};

} // namespace studycenter
