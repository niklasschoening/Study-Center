#pragma once

#include "content_block_extractor.h"
#include "file_scanner.h"
#include <string>
#include <vector>
#include <map>
#include <filesystem>
#include <set>

namespace studycenter {

/**
 * @brief Generates formula collection markdown files
 *
 * Collects all formula blocks from vault notes and generates
 * consolidated Formelsammlung_<Category>.md files with backlinks.
 */
class FormulaCollectionGenerator {
public:
    FormulaCollectionGenerator() = default;
    ~FormulaCollectionGenerator() = default;

    // Delete copy constructor/assignment
    FormulaCollectionGenerator(const FormulaCollectionGenerator&) = delete;
    FormulaCollectionGenerator& operator=(const FormulaCollectionGenerator&) = delete;

    /**
     * @brief Generate formula collection for a specific category
     *
     * @param vaultPath Path to vault root
     * @param category Category/subject name (e.g., "Mathe")
     * @return Path to generated collection file
     * @throws std::runtime_error if vault path invalid or generation fails
     */
    std::filesystem::path generate(
        const std::filesystem::path& vaultPath,
        const std::string& category
    );

    /**
     * @brief Generate formula collections for all categories
     *
     * Scans entire vault and creates collection for each category found
     *
     * @param vaultPath Path to vault root
     * @return Map of category -> generated file path
     */
    std::map<std::string, std::filesystem::path> generateAll(
        const std::filesystem::path& vaultPath
    );

private:
    /**
     * @brief Collect all formula blocks for a category
     */
    std::vector<ContentBlock> collectFormulas(
        const std::filesystem::path& vaultPath,
        const std::string& category
    );

    /**
     * @brief Write formula collection to markdown file
     */
    void writeCollection(
        const std::filesystem::path& outputPath,
        const std::string& category,
        const std::vector<ContentBlock>& formulas
    );

    /**
     * @brief Create Obsidian link from file path
     *
     * Converts absolute path to [[relative/path]] format
     */
    std::string createObsidianLink(
        const std::filesystem::path& filePath,
        const std::filesystem::path& vaultPath
    );

    /**
     * @brief Deduplicate formulas by content
     *
     * Removes duplicate formulas, keeping the first occurrence
     */
    std::vector<ContentBlock> deduplicateFormulas(
        const std::vector<ContentBlock>& formulas
    );

    /**
     * @brief Check if vault path is valid
     */
    bool isValidVaultPath(const std::filesystem::path& path);
};

} // namespace studycenter
