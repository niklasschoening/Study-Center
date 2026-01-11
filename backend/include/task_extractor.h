#pragma once

#include "content_block_extractor.h"
#include "markdown_parser.h"
#include <string>
#include <vector>
#include <optional>

namespace studycenter {

/**
 * @brief Represents a task extracted from notes
 */
struct Task {
    std::string id;          // UUID
    std::string title;       // Task title (first line)
    std::string description; // Additional details
    std::string category;    // Category/subject (e.g., "Mathe")
    std::string dueDate;     // Due date (ISO format "YYYY-MM-DD" or empty)
    bool completed;          // Completion status
    std::string sourceFile;  // Source markdown file
    int lineNumber;          // Line number in source file
};

/**
 * @brief Extracts tasks from markdown notes
 *
 * Recognizes patterns like:
 * #Task=Mathe
 * - [ ] Übungsblatt 3 lösen @2025-01-12
 * Aufgaben 1-5 durcharbeiten
 * ----
 */
class TaskExtractor {
public:
    TaskExtractor() = default;
    ~TaskExtractor() = default;

    // Delete copy constructor/assignment
    TaskExtractor(const TaskExtractor&) = delete;
    TaskExtractor& operator=(const TaskExtractor&) = delete;

    /**
     * @brief Extract all tasks from a vault
     *
     * @param vaultPath Path to vault root
     * @return Vector of extracted tasks
     */
    std::vector<Task> extractFromVault(const std::filesystem::path& vaultPath);

    /**
     * @brief Extract tasks from content blocks
     *
     * @param blocks Content blocks (filtered for TASK type)
     * @return Vector of tasks
     */
    std::vector<Task> extractFromBlocks(const std::vector<ContentBlock>& blocks);

    /**
     * @brief Extract task from a single content block
     *
     * @param block Content block with type TASK
     * @return Parsed task
     */
    Task extractFromBlock(const ContentBlock& block);

private:
    /**
     * @brief Parse task content to extract title, due date, completion status
     *
     * Recognizes:
     * - [ ] Title @2025-01-12
     * - [x] Completed task
     * Plain title without checkbox
     */
    struct ParsedTaskContent {
        std::string title;
        std::string description;
        std::optional<std::string> dueDate;
        bool completed;
    };

    ParsedTaskContent parseTaskContent(const std::string& content);

    /**
     * @brief Generate UUID for task
     */
    std::string generateTaskId();

    /**
     * @brief Extract due date from text (@YYYY-MM-DD format)
     */
    std::optional<std::string> extractDueDate(const std::string& text);

    /**
     * @brief Trim whitespace
     */
    std::string trim(const std::string& str);
};

} // namespace studycenter
