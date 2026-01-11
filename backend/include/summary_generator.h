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
 * @brief Generates summary collection markdown files
 *
 * Collects all summary blocks from vault notes and generates
 * consolidated Zusammenfassung_<Category>.md files with backlinks.
 * Summaries are sorted chronologically (newest first).
 */
class SummaryGenerator {
public:
    SummaryGenerator() = default;
    ~SummaryGenerator() = default;

    // Delete copy constructor/assignment
    SummaryGenerator(const SummaryGenerator&) = delete;
    SummaryGenerator& operator=(const SummaryGenerator&) = delete;

    /**
     * @brief Generate summary collection for a specific category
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
     * @brief Generate summary collections for all categories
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
     * @brief Collect all summary blocks for a category
     */
    std::vector<ContentBlock> collectSummaries(
        const std::filesystem::path& vaultPath,
        const std::string& category
    );

    /**
     * @brief Write summary collection to markdown file
     */
    void writeCollection(
        const std::filesystem::path& outputPath,
        const std::string& category,
        const std::vector<ContentBlock>& summaries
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
     * @brief Deduplicate summaries by content
     *
     * Removes duplicate summaries, keeping the first occurrence
     */
    std::vector<ContentBlock> deduplicateSummaries(
        const std::vector<ContentBlock>& summaries
    );

    /**
     * @brief Sort summaries chronologically (newest first)
     *
     * Uses file modification time for sorting
     */
    std::vector<ContentBlock> sortSummariesByDate(
        const std::vector<ContentBlock>& summaries,
        const std::filesystem::path& vaultPath
    );

    /**
     * @brief Check if vault path is valid
     */
    bool isValidVaultPath(const std::filesystem::path& path);

    /**
     * @brief Extract date from summary content or file
     *
     * Looks for date patterns like YYYY-MM-DD in content or uses file date
     */
    std::string extractDate(
        const ContentBlock& summary,
        const std::filesystem::path& vaultPath
    );
};

} // namespace studycenter
