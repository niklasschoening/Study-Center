#include "file_watcher.h"
#include <iostream>

namespace studycenter {

FileWatcher::FileWatcher(
    const std::filesystem::path& watchPath,
    int pollIntervalMs,
    int debounceMs
)
    : watchPath_(watchPath)
    , pollIntervalMs_(pollIntervalMs)
    , debounceMs_(debounceMs)
    , running_(false)
{
    if (!std::filesystem::exists(watchPath_)) {
        throw std::runtime_error("Watch path does not exist: " + watchPath_.string());
    }
}

FileWatcher::~FileWatcher() {
    stop();
}

void FileWatcher::start() {
    if (running_) {
        return;
    }

    running_ = true;

    // Initial scan to populate file states
    scanDirectory();

    // Start watch thread
    watchThread_ = std::thread(&FileWatcher::watchLoop, this);

    std::cout << "[FileWatcher] Started watching: " << watchPath_ << std::endl;
}

void FileWatcher::stop() {
    if (!running_) {
        return;
    }

    running_ = false;

    if (watchThread_.joinable()) {
        watchThread_.join();
    }

    std::cout << "[FileWatcher] Stopped watching: " << watchPath_ << std::endl;
}

void FileWatcher::onFileCreated(std::function<void(const std::filesystem::path&)> callback) {
    std::lock_guard<std::mutex> lock(callbacksMutex_);
    onCreatedCallback_ = callback;
}

void FileWatcher::onFileModified(std::function<void(const std::filesystem::path&)> callback) {
    std::lock_guard<std::mutex> lock(callbacksMutex_);
    onModifiedCallback_ = callback;
}

void FileWatcher::onFileDeleted(std::function<void(const std::filesystem::path&)> callback) {
    std::lock_guard<std::mutex> lock(callbacksMutex_);
    onDeletedCallback_ = callback;
}

void FileWatcher::watchLoop() {
    while (running_) {
        // Scan for changes
        scanDirectory();

        // Process debounced events
        processDebouncedEvents();

        // Sleep for poll interval
        std::this_thread::sleep_for(std::chrono::milliseconds(pollIntervalMs_));
    }
}

void FileWatcher::scanDirectory() {
    std::lock_guard<std::mutex> lock(fileStatesMutex_);

    // Track current files
    std::map<std::filesystem::path, FileMetadata> currentFiles;

    // Scan directory recursively
    try {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(watchPath_)) {
            if (!entry.is_regular_file()) {
                continue;
            }

            const auto& path = entry.path();

            if (!shouldWatch(path)) {
                continue;
            }

            FileMetadata metadata = getFileMetadata(path);
            currentFiles[path] = metadata;

            // Check if file is new or modified
            auto it = fileStates_.find(path);
            if (it == fileStates_.end()) {
                // New file
                FileChangeEvent event;
                event.filePath = path;
                event.type = FileChangeType::CREATED;
                event.timestamp = std::chrono::system_clock::now();

                std::lock_guard<std::mutex> debounceLock(debouncedEventsMutex_);
                debouncedEvents_[path] = {event, event.timestamp, false};

                std::cout << "[FileWatcher] Detected: Created " << path.filename() << std::endl;

            } else if (it->second.lastWriteTime != metadata.lastWriteTime ||
                       it->second.size != metadata.size) {
                // Modified file
                FileChangeEvent event;
                event.filePath = path;
                event.type = FileChangeType::MODIFIED;
                event.timestamp = std::chrono::system_clock::now();

                std::lock_guard<std::mutex> debounceLock(debouncedEventsMutex_);
                debouncedEvents_[path] = {event, event.timestamp, false};

                std::cout << "[FileWatcher] Detected: Modified " << path.filename() << std::endl;
            }
        }

        // Check for deleted files
        for (const auto& [path, metadata] : fileStates_) {
            if (currentFiles.find(path) == currentFiles.end()) {
                // File was deleted
                FileChangeEvent event;
                event.filePath = path;
                event.type = FileChangeType::DELETED;
                event.timestamp = std::chrono::system_clock::now();

                std::lock_guard<std::mutex> debounceLock(debouncedEventsMutex_);
                debouncedEvents_[path] = {event, event.timestamp, false};

                std::cout << "[FileWatcher] Detected: Deleted " << path.filename() << std::endl;
            }
        }

        // Update file states
        fileStates_ = currentFiles;

    } catch (const std::filesystem::filesystem_error& e) {
        std::cerr << "[FileWatcher] Error scanning directory: " << e.what() << std::endl;
    }
}

void FileWatcher::processDebouncedEvents() {
    std::lock_guard<std::mutex> lock(debouncedEventsMutex_);
    auto now = std::chrono::system_clock::now();

    for (auto it = debouncedEvents_.begin(); it != debouncedEvents_.end(); ) {
        auto& [path, debouncedEvent] = *it;

        // Check if debounce time has passed
        auto timeSinceLastSeen = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - debouncedEvent.lastSeenTime
        ).count();

        if (timeSinceLastSeen >= debounceMs_ && !debouncedEvent.processed) {
            // Process event
            const auto& event = debouncedEvent.event;

            std::cout << "[FileWatcher] Processing: ";
            switch (event.type) {
                case FileChangeType::CREATED:
                    std::cout << "Created ";
                    break;
                case FileChangeType::MODIFIED:
                    std::cout << "Modified ";
                    break;
                case FileChangeType::DELETED:
                    std::cout << "Deleted ";
                    break;
            }
            std::cout << event.filePath.filename() << std::endl;

            // Call callbacks
            {
                std::lock_guard<std::mutex> callbackLock(callbacksMutex_);

                switch (event.type) {
                    case FileChangeType::CREATED:
                        if (onCreatedCallback_) {
                            onCreatedCallback_(event.filePath);
                        }
                        break;
                    case FileChangeType::MODIFIED:
                        if (onModifiedCallback_) {
                            onModifiedCallback_(event.filePath);
                        }
                        break;
                    case FileChangeType::DELETED:
                        if (onDeletedCallback_) {
                            onDeletedCallback_(event.filePath);
                        }
                        break;
                }
            }

            // Mark as processed
            debouncedEvent.processed = true;

            // Remove processed event after some time
            it = debouncedEvents_.erase(it);
        } else {
            ++it;
        }
    }
}

bool FileWatcher::shouldWatch(const std::filesystem::path& path) const {
    // Only watch .md files
    return path.extension() == ".md";
}

FileWatcher::FileMetadata FileWatcher::getFileMetadata(const std::filesystem::path& path) const {
    FileMetadata metadata;
    metadata.exists = std::filesystem::exists(path);

    if (metadata.exists) {
        metadata.lastWriteTime = std::filesystem::last_write_time(path);
        metadata.size = std::filesystem::file_size(path);
    }

    return metadata;
}

} // namespace studycenter
