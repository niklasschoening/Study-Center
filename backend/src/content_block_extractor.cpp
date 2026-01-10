#include "content_block_extractor.h"
#include <regex>
#include <sstream>
#include <iostream>

namespace studycenter {

std::vector<ContentBlock> ContentBlockExtractor::extract(
    const MarkdownDocument& doc,
    const std::string& sourceFile
) {
    return extractFromString(doc.body, sourceFile);
}

std::vector<ContentBlock> ContentBlockExtractor::extractFromString(
    const std::string& content,
    const std::string& sourceFile
) {
    std::vector<ContentBlock> blocks;

    // Regex pattern for: #Type=Category
    // Matches lines starting with # followed by word, =, and category
    std::regex blockStartRegex(R"(^#(\w+)=(.+)$)", std::regex::multiline);

    // Find all block starts
    auto blockStartsBegin = std::sregex_iterator(content.begin(), content.end(), blockStartRegex);
    auto blockStartsEnd = std::sregex_iterator();

    for (auto it = blockStartsBegin; it != blockStartsEnd; ++it) {
        std::smatch match = *it;

        // Extract type and category
        std::string typeStr = trim(match[1].str());
        std::string category = trim(match[2].str());

        // Try to parse block type
        BlockType type;
        try {
            type = parseBlockType(typeStr);
        } catch (const std::invalid_argument&) {
            // Unknown block type, skip
            continue;
        }

        // Find the position after the tag line
        size_t tagEndPos = match.position() + match.length();

        // Find next newline after tag
        size_t contentStartPos = content.find('\n', tagEndPos);
        if (contentStartPos == std::string::npos) {
            continue;
        }
        contentStartPos++; // Skip the newline

        // Find the delimiter (----)
        size_t delimiterPos = content.find("\n----", contentStartPos);
        if (delimiterPos == std::string::npos) {
            // Also try ---- at start of line
            delimiterPos = content.find("----", contentStartPos);
        }

        if (delimiterPos == std::string::npos) {
            // No delimiter found, skip this block
            continue;
        }

        // Extract content between tag and delimiter
        std::string blockContent = content.substr(
            contentStartPos,
            delimiterPos - contentStartPos
        );

        // Trim the content
        blockContent = trim(blockContent);

        // Get line number
        int lineNum = getLineNumber(content, match.position());

        // Create content block
        ContentBlock block;
        block.type = type;
        block.category = category;
        block.content = blockContent;
        block.sourceFile = sourceFile;
        block.lineNumber = lineNum;

        blocks.push_back(block);

        std::cout << "[ContentBlockExtractor] Found " << blockTypeToString(type)
                  << " block in category '" << category << "' at line " << lineNum << std::endl;
    }

    std::cout << "[ContentBlockExtractor] Extracted " << blocks.size()
              << " blocks from " << sourceFile << std::endl;

    return blocks;
}

BlockType ContentBlockExtractor::parseBlockType(const std::string& tag) {
    if (tag == "Formel" || tag == "Formula") {
        return BlockType::FORMULA;
    } else if (tag == "Task" || tag == "Aufgabe") {
        return BlockType::TASK;
    } else if (tag == "Termin" || tag == "Event") {
        return BlockType::EVENT;
    } else if (tag == "Zusammenfassung" || tag == "Summary") {
        return BlockType::SUMMARY;
    } else {
        throw std::invalid_argument("Unknown block type: " + tag);
    }
}

std::string ContentBlockExtractor::blockTypeToString(BlockType type) {
    switch (type) {
        case BlockType::FORMULA: return "FORMULA";
        case BlockType::TASK: return "TASK";
        case BlockType::EVENT: return "EVENT";
        case BlockType::SUMMARY: return "SUMMARY";
        default: return "UNKNOWN";
    }
}

std::string ContentBlockExtractor::trim(const std::string& str) {
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }

    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

int ContentBlockExtractor::getLineNumber(const std::string& text, size_t position) {
    int lineNum = 1;
    for (size_t i = 0; i < position && i < text.length(); ++i) {
        if (text[i] == '\n') {
            lineNum++;
        }
    }
    return lineNum;
}

} // namespace studycenter
