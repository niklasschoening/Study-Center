#include "file_scanner.h"
#include <algorithm>
#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace studycenter {

std::vector<FileMetadata> FileScanner::scanVault(const std::filesystem::path& vaultPath) {
    // Validate vault path
    if (!std::filesystem::exists(vaultPath)) {
        throw std::filesystem::filesystem_error(
            "Vault path does not exist",
            vaultPath,
            std::make_error_code(std::errc::no_such_file_or_directory)
        );
    }

    if (!std::filesystem::is_directory(vaultPath)) {
        throw std::filesystem::filesystem_error(
            "Vault path is not a directory",
            vaultPath,
            std::make_error_code(std::errc::not_a_directory)
        );
    }

    std::cout << "[FileScanner] Scanning vault: " << vaultPath << std::endl;

    std::vector<FileMetadata> files;
    files.reserve(100); // Reserve space for better performance

    // Recursively iterate through all files
    try {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(vaultPath)) {
            // Skip directories
            if (!entry.is_regular_file()) {
                continue;
            }

            // Check if it's a markdown file
            if (!isMarkdownFile(entry.path())) {
                continue;
            }

            // Skip auto-generated files
            if (entry.path().string().find("_auto_generated") != std::string::npos) {
                continue;
            }

            // Extract metadata
            FileMetadata meta;
            meta.path = std::filesystem::relative(entry.path(), vaultPath);
            meta.filename = entry.path().filename().string();
            meta.size = entry.file_size();
            meta.modified = fileTimeToString(entry.last_write_time());
            meta.module = extractModule(entry.path(), vaultPath);

            files.push_back(std::move(meta));
        }
    } catch (const std::filesystem::filesystem_error& e) {
        std::cerr << "[FileScanner] Error during scan: " << e.what() << std::endl;
        throw;
    }

    std::cout << "[FileScanner] Found " << files.size() << " markdown files" << std::endl;

    return files;
}

bool FileScanner::isMarkdownFile(const std::filesystem::path& path) const {
    return path.extension() == ".md";
}

std::string FileScanner::extractModule(
    const std::filesystem::path& path,
    const std::filesystem::path& vaultPath
) const {
    // Get relative path from vault root
    auto relativePath = std::filesystem::relative(path, vaultPath);

    // Get parent path (remove filename)
    auto parentPath = relativePath.parent_path();

    // If file is directly in vault root, no module
    if (parentPath.empty()) {
        return "Root";
    }

    // First directory component is the module
    // Example: Mathe/Subdir/file.md -> "Mathe"
    auto it = parentPath.begin();
    if (it != parentPath.end()) {
        return it->string();
    }

    return "Unknown";
}

std::string FileScanner::fileTimeToString(const std::filesystem::file_time_type& ftime) const {
    // Convert to system time
    auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        ftime - std::filesystem::file_time_type::clock::now() +
        std::chrono::system_clock::now()
    );

    // Convert to time_t
    auto tt = std::chrono::system_clock::to_time_t(sctp);

    // Format as ISO 8601
    std::ostringstream oss;
    oss << std::put_time(std::gmtime(&tt), "%Y-%m-%dT%H:%M:%SZ");

    return oss.str();
}

bool FileScanner::isSystemFile(const std::string& filename) const {
    // System files that should be hidden in UI
    static const std::vector<std::string> systemFiles = {
        "Termine.md",
        "Aufgaben.md",
        "Tasks.md",
        "Events.md"
    };

    for (const auto& sysFile : systemFiles) {
        if (filename == sysFile) {
            return true;
        }
    }

    // Also check for auto-generated files
    if (filename.find("_auto_generated") != std::string::npos) {
        return true;
    }

    // Check for Formelsammlung files
    if (filename.find("Formelsammlung_") == 0) {
        return true;
    }

    return false;
}

FileTreeEntry FileScanner::scanModuleTree(
    const std::filesystem::path& modulePath,
    const std::filesystem::path& vaultPath
) {
    FileTreeEntry root;
    root.name = modulePath.filename().string();
    root.path = std::filesystem::relative(modulePath, vaultPath).string();
    root.type = "folder";
    root.extension = "";
    root.size = 0;
    root.isSystemFile = false;

    if (!std::filesystem::exists(modulePath) || !std::filesystem::is_directory(modulePath)) {
        std::cerr << "[FileScanner] Module path does not exist or is not a directory: "
                  << modulePath << std::endl;
        return root;
    }

    try {
        root.modified = fileTimeToString(std::filesystem::last_write_time(modulePath));
    } catch (...) {
        root.modified = "";
    }

    // Scan directory contents
    try {
        std::vector<FileTreeEntry> folders;
        std::vector<FileTreeEntry> files;

        for (const auto& entry : std::filesystem::directory_iterator(modulePath)) {
            FileTreeEntry item;
            item.name = entry.path().filename().string();
            item.path = std::filesystem::relative(entry.path(), vaultPath).string();

            // Skip hidden files/folders (starting with .)
            if (item.name[0] == '.') {
                continue;
            }

            try {
                item.modified = fileTimeToString(entry.last_write_time());
            } catch (...) {
                item.modified = "";
            }

            if (entry.is_directory()) {
                // Recursively scan subdirectory
                item = scanModuleTree(entry.path(), vaultPath);
                folders.push_back(std::move(item));
            } else if (entry.is_regular_file()) {
                item.type = "file";
                item.extension = entry.path().extension().string();
                item.size = entry.file_size();
                item.isSystemFile = isSystemFile(item.name);
                files.push_back(std::move(item));
            }
        }

        // Sort folders and files alphabetically
        std::sort(folders.begin(), folders.end(),
            [](const FileTreeEntry& a, const FileTreeEntry& b) {
                return a.name < b.name;
            });
        std::sort(files.begin(), files.end(),
            [](const FileTreeEntry& a, const FileTreeEntry& b) {
                return a.name < b.name;
            });

        // Add folders first, then files
        root.children.reserve(folders.size() + files.size());
        for (auto& folder : folders) {
            root.children.push_back(std::move(folder));
        }
        for (auto& file : files) {
            root.children.push_back(std::move(file));
        }

    } catch (const std::filesystem::filesystem_error& e) {
        std::cerr << "[FileScanner] Error scanning module tree: " << e.what() << std::endl;
    }

    std::cout << "[FileScanner] Scanned module tree: " << root.name
              << " (" << root.children.size() << " items)" << std::endl;

    return root;
}

} // namespace studycenter
