#include "content_block_extractor.h"
#include <regex>
#include <sstream>
#include <iostream>
#include <filesystem>
#include <algorithm>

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

    // Extract default category from source file path (module = first subfolder)
    std::string defaultCategory = extractCategoryFromPath(sourceFile);

    // Two regex patterns for backwards compatibility:
    // 1. Old format: #Type=Category (explicit category) - must be only thing on the line
    // 2. New format: #Type (without =Category) - Category derived from folder
    // IMPORTANT: Only match single # (not ## or more) to avoid matching Markdown headings
    std::regex blockStartWithCategoryRegex(R"(^#(Formel|Formula|Task|Aufgabe|Termin|Event|Zusammenfassung|Summary)=(.+)$)", std::regex::multiline);
    std::regex blockStartSimpleRegex(R"(^#(Formel|Formula|Task|Aufgabe|Termin|Event|Zusammenfassung|Summary)\s*$)", std::regex::multiline);

    // Collect all tag positions (both formats) for boundary checking
    std::vector<size_t> allTagPositions;

    auto collectTagPositions = [&](const std::regex& regex) {
        auto begin = std::sregex_iterator(content.begin(), content.end(), regex);
        auto end = std::sregex_iterator();
        for (auto it = begin; it != end; ++it) {
            allTagPositions.push_back(it->position());
        }
    };
    collectTagPositions(blockStartWithCategoryRegex);
    collectTagPositions(blockStartSimpleRegex);
    std::sort(allTagPositions.begin(), allTagPositions.end());

    // Helper: find the closest ---- delimiter after contentStartPos,
    // but before the next tag (to avoid grabbing content from another block)
    auto findDelimiter = [&](size_t contentStartPos, size_t tagPos) -> size_t {
        // Find the next tag after this one (as upper boundary)
        size_t upperBound = std::string::npos;
        for (size_t pos : allTagPositions) {
            if (pos > tagPos) {
                upperBound = pos;
                break;
            }
        }

        // Search for ---- delimiter between content start and upper boundary
        size_t searchEnd = (upperBound != std::string::npos) ? upperBound : content.length();
        size_t pos = contentStartPos;

        while (pos < searchEnd) {
            size_t found = content.find("----", pos);
            if (found == std::string::npos || found >= searchEnd) {
                return std::string::npos;
            }
            // Verify it's at the start of a line (preceded by newline or is at position 0)
            if (found == 0 || content[found - 1] == '\n') {
                return found;
            }
            pos = found + 4;
        }

        return std::string::npos;
    };

    // First, find all blocks with explicit category (old format: #Formel=Mathe)
    auto blockStartsBegin = std::sregex_iterator(content.begin(), content.end(), blockStartWithCategoryRegex);
    auto blockStartsEnd = std::sregex_iterator();

    for (auto it = blockStartsBegin; it != blockStartsEnd; ++it) {
        std::smatch match = *it;

        std::string typeStr = trim(match[1].str());
        std::string category = trim(match[2].str());

        BlockType type;
        try {
            type = parseBlockType(typeStr);
        } catch (const std::invalid_argument&) {
            continue;
        }

        size_t tagPos = match.position();
        size_t tagEndPos = tagPos + match.length();
        size_t contentStartPos = content.find('\n', tagEndPos);
        if (contentStartPos == std::string::npos) {
            continue;
        }
        contentStartPos++;

        size_t delimiterPos = findDelimiter(contentStartPos, tagPos);
        if (delimiterPos == std::string::npos) {
            continue;
        }

        std::string blockContent = content.substr(contentStartPos, delimiterPos - contentStartPos);
        blockContent = trim(blockContent);

        if (blockContent.empty()) {
            continue;
        }

        int lineNum = getLineNumber(content, tagPos);

        ContentBlock block;
        block.type = type;
        block.category = category;
        block.content = blockContent;
        block.sourceFile = sourceFile;
        block.lineNumber = lineNum;

        blocks.push_back(block);

        std::cout << "[ContentBlockExtractor] Found " << blockTypeToString(type)
                  << " block (explicit category: '" << category << "') at line " << lineNum << std::endl;
    }

    // Then, find all blocks with simple format (new format: #Formula without =Category)
    auto simpleBlocksBegin = std::sregex_iterator(content.begin(), content.end(), blockStartSimpleRegex);
    auto simpleBlocksEnd = std::sregex_iterator();

    for (auto it = simpleBlocksBegin; it != simpleBlocksEnd; ++it) {
        std::smatch match = *it;

        std::string typeStr = trim(match[1].str());

        BlockType type;
        try {
            type = parseBlockType(typeStr);
        } catch (const std::invalid_argument&) {
            continue;
        }

        size_t tagPos = match.position();
        size_t tagEndPos = tagPos + match.length();
        size_t contentStartPos = content.find('\n', tagEndPos);
        if (contentStartPos == std::string::npos) {
            continue;
        }
        contentStartPos++;

        size_t delimiterPos = findDelimiter(contentStartPos, tagPos);
        if (delimiterPos == std::string::npos) {
            continue;
        }

        std::string blockContent = content.substr(contentStartPos, delimiterPos - contentStartPos);
        blockContent = trim(blockContent);

        if (blockContent.empty()) {
            continue;
        }

        int lineNum = getLineNumber(content, tagPos);

        ContentBlock block;
        block.type = type;
        block.category = defaultCategory;  // Use category from folder path
        block.content = blockContent;
        block.sourceFile = sourceFile;
        block.lineNumber = lineNum;

        blocks.push_back(block);

        std::cout << "[ContentBlockExtractor] Found " << blockTypeToString(type)
                  << " block (folder category: '" << defaultCategory << "') at line " << lineNum << std::endl;
    }

    std::cout << "[ContentBlockExtractor] Extracted " << blocks.size()
              << " blocks from " << sourceFile << std::endl;

    return blocks;
}

std::string ContentBlockExtractor::extractCategoryFromPath(const std::string& filePath) {
    namespace fs = std::filesystem;

    try {
        fs::path path(filePath);

        // Get the parent directory
        // For paths like "Mathe_1/Aufschrieb/file.md", we want "Mathe_1"
        auto parent = path.parent_path();
        std::string parentName = parent.filename().string();

        // If parent is a typical subfolder (Aufschrieb, Formelsammlung, Zusammenfassungen, etc.), go one level up
        if (parentName == "Aufschrieb" || parentName == "Formelsammlung" ||
            parentName == "Zusammenfassungen" || parentName == "Übungen" ||
            parentName == "Skripte" || parentName == "Notizen" ||
            parentName == "_auto_generated") {
            parent = parent.parent_path();
            parentName = parent.filename().string();
        }

        return parentName.empty() ? "Unknown" : parentName;
    } catch (...) {
        return "Unknown";
    }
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
