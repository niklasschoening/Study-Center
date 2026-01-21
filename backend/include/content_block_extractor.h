#pragma once

#include "markdown_parser.h"
#include <string>
#include <vector>

namespace studycenter {

/**
 * @brief Types of content blocks
 */
enum class BlockType {
    FORMULA,       // #Formel=
    TASK,          // #Task=
    EVENT,         // #Termin=
    SUMMARY        // #Zusammenfassung=
};

/**
 * @brief Extracted content block from markdown
 */
struct ContentBlock {
    BlockType type;          // Type of block
    std::string category;    // Category/subject (e.g., "Mathe")
    std::string content;     // Content between tag and delimiter
    std::string sourceFile;  // Source markdown file
    int lineNumber;          // Line number where block starts
};

/**
 * @brief Extracts tagged content blocks from markdown documents
 *
 * Recognizes two patterns (backwards compatible):
 * 1. New format: #Formel ... ---- (category derived from folder)
 * 2. Old format: #Formel=Mathe ... ---- (explicit category)
 *
 * Example:
 * #Formula
 * E = mc²
 * ----
 */
class ContentBlockExtractor {
public:
    ContentBlockExtractor() = default;
    ~ContentBlockExtractor() = default;

    // Delete copy constructor/assignment
    ContentBlockExtractor(const ContentBlockExtractor&) = delete;
    ContentBlockExtractor& operator=(const ContentBlockExtractor&) = delete;

    /**
     * @brief Extract all content blocks from a markdown document
     *
     * @param doc Parsed markdown document
     * @param sourceFile Path to source file (for backlinks)
     * @return Vector of extracted content blocks
     */
    std::vector<ContentBlock> extract(
        const MarkdownDocument& doc,
        const std::string& sourceFile
    );

    /**
     * @brief Extract content blocks from raw markdown string
     *
     * @param content Markdown content
     * @param sourceFile Path to source file
     * @return Vector of extracted content blocks
     */
    std::vector<ContentBlock> extractFromString(
        const std::string& content,
        const std::string& sourceFile
    );

private:
    /**
     * @brief Parse block type from tag string
     *
     * @param tag Tag string (e.g., "Formel", "Task")
     * @return BlockType or throws if unknown
     */
    BlockType parseBlockType(const std::string& tag);

    /**
     * @brief Convert BlockType to string
     */
    std::string blockTypeToString(BlockType type);

    /**
     * @brief Trim whitespace from string
     */
    std::string trim(const std::string& str);

    /**
     * @brief Count line number in text up to position
     */
    int getLineNumber(const std::string& text, size_t position);

    /**
     * @brief Extract category/module from file path
     *
     * Uses the first significant parent folder as category.
     * E.g., "Mathe_1/Aufschrieb/file.md" -> "Mathe_1"
     */
    std::string extractCategoryFromPath(const std::string& filePath);
};

} // namespace studycenter
