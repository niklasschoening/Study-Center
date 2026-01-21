#pragma once

#include <filesystem>
#include <vector>
#include <string>

namespace studycenter {

/**
 * @brief Metadata for a markdown file
 */
struct FileMetadata {
    std::filesystem::path path;      // Relative path from vault root
    std::string filename;             // File name (e.g., "Note.md")
    size_t size;                      // File size in bytes
    std::string modified;             // Last modified timestamp (ISO 8601)
    std::string module;               // Extracted module/category (e.g., "Mathe")
};

/**
 * @brief Entry for file tree (file or folder)
 */
struct FileTreeEntry {
    std::string name;                 // File or folder name
    std::string path;                 // Full relative path from vault
    std::string type;                 // "file" or "folder"
    std::string extension;            // File extension (empty for folders)
    size_t size;                      // File size (0 for folders)
    std::string modified;             // Last modified timestamp
    std::vector<FileTreeEntry> children; // Children (for folders)
    bool isSystemFile;                // Is this a system file (Termine.md, Aufgaben.md)?
};

/**
 * @brief Scans Obsidian vault directories for markdown files
 *
 * Recursively traverses vault structure and extracts metadata
 * from all .md files found.
 */
class FileScanner {
public:
    FileScanner() = default;
    ~FileScanner() = default;

    // Delete copy constructor/assignment
    FileScanner(const FileScanner&) = delete;
    FileScanner& operator=(const FileScanner&) = delete;

    /**
     * @brief Scan vault directory for markdown files
     *
     * Recursively scans the vault directory and collects metadata
     * for all .md files. Extracts module name from folder structure.
     *
     * @param vaultPath Absolute path to vault root directory
     * @return Vector of file metadata for all .md files
     * @throws std::filesystem::filesystem_error if path is invalid
     */
    std::vector<FileMetadata> scanVault(const std::filesystem::path& vaultPath);

    /**
     * @brief Scan a module directory for all files as a tree structure
     *
     * @param modulePath Absolute path to module directory
     * @param vaultPath Absolute path to vault root
     * @return File tree structure with folders and all file types
     */
    FileTreeEntry scanModuleTree(
        const std::filesystem::path& modulePath,
        const std::filesystem::path& vaultPath
    );

private:
    /**
     * @brief Check if file is a markdown file
     */
    bool isMarkdownFile(const std::filesystem::path& path) const;

    /**
     * @brief Extract module name from file path
     *
     * Assumes vault structure: Vault/Module/Subdir/file.md
     * Extracts "Module" as the module name.
     *
     * @param path File path relative to vault
     * @param vaultPath Vault root path
     * @return Module name or "Unknown"
     */
    std::string extractModule(
        const std::filesystem::path& path,
        const std::filesystem::path& vaultPath
    ) const;

    /**
     * @brief Convert file time to ISO 8601 string
     */
    std::string fileTimeToString(const std::filesystem::file_time_type& ftime) const;

    /**
     * @brief Check if file is a system file (Termine.md, Aufgaben.md, etc.)
     */
    bool isSystemFile(const std::string& filename) const;
};

} // namespace studycenter
