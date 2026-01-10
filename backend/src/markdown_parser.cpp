#include "markdown_parser.h"
#include <fstream>
#include <sstream>
#include <regex>
#include <iostream>

namespace studycenter {

MarkdownDocument MarkdownParser::parse(const std::filesystem::path& filePath) {
    std::string content = readFile(filePath);
    return parseString(content);
}

MarkdownDocument MarkdownParser::parseString(const std::string& content) {
    MarkdownDocument doc;
    doc.rawContent = content;
    doc.frontmatter = parseFrontmatter(content);
    doc.body = extractBody(content);
    doc.headings = extractHeadings(doc.body);
    doc.links = extractLinks(doc.body);

    return doc;
}

std::map<std::string, std::string> MarkdownParser::parseFrontmatter(const std::string& content) {
    std::map<std::string, std::string> frontmatter;

    // Check if content starts with ---
    if (content.substr(0, 3) != "---") {
        return frontmatter;
    }

    // Find end of frontmatter (second ---)
    size_t endPos = content.find("\n---\n", 3);
    if (endPos == std::string::npos) {
        endPos = content.find("\n---\r\n", 3);
    }

    if (endPos == std::string::npos) {
        return frontmatter;
    }

    // Extract frontmatter content
    std::string frontmatterContent = content.substr(4, endPos - 4);

    // Parse YAML-style key: value pairs
    std::istringstream stream(frontmatterContent);
    std::string line;

    while (std::getline(stream, line)) {
        // Skip empty lines
        if (line.empty() || line.find_first_not_of(" \t\r\n") == std::string::npos) {
            continue;
        }

        // Find colon separator
        size_t colonPos = line.find(':');
        if (colonPos != std::string::npos) {
            std::string key = trim(line.substr(0, colonPos));
            std::string value = trim(line.substr(colonPos + 1));

            // Remove quotes if present
            if (!value.empty() && (value.front() == '"' || value.front() == '\'')) {
                value = value.substr(1, value.length() - 2);
            }

            frontmatter[key] = value;
        }
    }

    return frontmatter;
}

std::string MarkdownParser::extractBody(const std::string& content) {
    // Check if content has frontmatter
    if (content.substr(0, 3) != "---") {
        return content;
    }

    // Find end of frontmatter
    size_t endPos = content.find("\n---\n", 3);
    if (endPos == std::string::npos) {
        endPos = content.find("\n---\r\n", 3);
    }

    if (endPos == std::string::npos) {
        return content;
    }

    // Return content after frontmatter
    return content.substr(endPos + 5);
}

std::vector<std::string> MarkdownParser::extractHeadings(const std::string& content) {
    std::vector<std::string> headings;

    // Regex to match headings: lines starting with # (one or more)
    std::regex headingRegex(R"(^#{1,6}\s+(.+)$)", std::regex::multiline);

    auto begin = std::sregex_iterator(content.begin(), content.end(), headingRegex);
    auto end = std::sregex_iterator();

    for (auto it = begin; it != end; ++it) {
        std::smatch match = *it;
        headings.push_back(trim(match[1].str()));
    }

    return headings;
}

std::vector<std::string> MarkdownParser::extractLinks(const std::string& content) {
    std::vector<std::string> links;

    // Regex to match [[link]] or [[link|display]]
    std::regex linkRegex(R"(\[\[([^\]]+)\]\])");

    auto begin = std::sregex_iterator(content.begin(), content.end(), linkRegex);
    auto end = std::sregex_iterator();

    for (auto it = begin; it != end; ++it) {
        std::smatch match = *it;
        std::string linkContent = match[1].str();

        // Handle [[link|display]] format
        size_t pipePos = linkContent.find('|');
        if (pipePos != std::string::npos) {
            linkContent = linkContent.substr(0, pipePos);
        }

        links.push_back(trim(linkContent));
    }

    return links;
}

std::string MarkdownParser::readFile(const std::filesystem::path& filePath) {
    std::ifstream file(filePath);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to open file: " + filePath.string());
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

std::string MarkdownParser::trim(const std::string& str) {
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }

    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

} // namespace studycenter
