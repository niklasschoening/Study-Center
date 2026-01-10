#pragma once

#include <string>
#include <vector>
#include <map>
#include <filesystem>

namespace studycenter {

/**
 * @brief Parsed markdown document structure
 */
struct MarkdownDocument {
    std::map<std::string, std::string> frontmatter;  // YAML frontmatter key-value pairs
    std::string body;                                 // Content without frontmatter
    std::vector<std::string> headings;               // All headings (# ## ###)
    std::vector<std::string> links;                  // All [[links]]
    std::string rawContent;                          // Original file content
};

/**
 * @brief Parser for Obsidian-flavored Markdown files
 *
 * Extracts frontmatter (YAML), body content, headings, and wiki-style links.
 */
class MarkdownParser {
public:
    MarkdownParser() = default;
    ~MarkdownParser() = default;

    // Delete copy constructor/assignment
    MarkdownParser(const MarkdownParser&) = delete;
    MarkdownParser& operator=(const MarkdownParser&) = delete;

    /**
     * @brief Parse a markdown file
     *
     * @param filePath Path to .md file
     * @return Parsed document structure
     * @throws std::runtime_error if file cannot be read
     */
    MarkdownDocument parse(const std::filesystem::path& filePath);

    /**
     * @brief Parse markdown from string content
     *
     * @param content Markdown content as string
     * @return Parsed document structure
     */
    MarkdownDocument parseString(const std::string& content);

private:
    /**
     * @brief Extract YAML frontmatter
     *
     * Looks for content between --- delimiters at start of file
     */
    std::map<std::string, std::string> parseFrontmatter(const std::string& content);

    /**
     * @brief Extract body content (without frontmatter)
     */
    std::string extractBody(const std::string& content);

    /**
     * @brief Extract all headings from content
     *
     * Finds lines starting with # ## ### etc.
     */
    std::vector<std::string> extractHeadings(const std::string& content);

    /**
     * @brief Extract Obsidian wiki-style links
     *
     * Finds all [[link]] patterns
     */
    std::vector<std::string> extractLinks(const std::string& content);

    /**
     * @brief Read file content to string
     */
    std::string readFile(const std::filesystem::path& filePath);

    /**
     * @brief Trim whitespace from string
     */
    std::string trim(const std::string& str);
};

} // namespace studycenter
