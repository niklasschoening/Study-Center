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
    // IMPORTANT: Only match known tag types to avoid matching arbitrary content
    // Note: Process line-by-line for MSVC compatibility (no std::regex::multiline)
    std::regex blockStartWithCategoryRegex(R"(^#(Formel|Formula|Task|Aufgabe|Termin|Event|Zusammenfassung|Summary)=(.+)$)");
    std::regex blockStartSimpleRegex(R"(^#(Formel|Formula|Task|Aufgabe|Termin|Event|Zusammenfassung|Summary)\s*$)");

    // First pass: collect all tag positions for boundary checking
    std::vector<size_t> allTagPositions;
    {
        std::istringstream scanStream(content);
        std::string scanLine;
        size_t scanPos = 0;

        while (std::getline(scanStream, scanLine)) {
            std::string cleanLine = scanLine;
            if (!cleanLine.empty() && cleanLine.back() == '\r') {
                cleanLine.pop_back();
            }

            std::smatch match;
            if (std::regex_match(cleanLine, match, blockStartWithCategoryRegex) ||
                std::regex_match(cleanLine, match, blockStartSimpleRegex)) {
                allTagPositions.push_back(scanPos);
            }

            scanPos += scanLine.length() + 1; // +1 for \n
        }
    }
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

    // Second pass: extract blocks line by line
    std::istringstream stream(content);
    std::string line;
    size_t lineStartPos = 0;

    while (std::getline(stream, line)) {
        // Remove trailing \r if present (Windows line endings)
        std::string cleanLine = line;
        if (!cleanLine.empty() && cleanLine.back() == '\r') {
            cleanLine.pop_back();
        }

        std::smatch match;
        bool isExplicitCategory = false;
        bool isSimpleFormat = false;

        if (std::regex_match(cleanLine, match, blockStartWithCategoryRegex)) {
            isExplicitCategory = true;
        } else if (std::regex_match(cleanLine, match, blockStartSimpleRegex)) {
            isSimpleFormat = true;
        }

        if (isExplicitCategory || isSimpleFormat) {
            std::string typeStr = trim(match[1].str());
            std::string category = isExplicitCategory ? trim(match[2].str()) : defaultCategory;

            BlockType type;
            try {
                type = parseBlockType(typeStr);
            } catch (const std::invalid_argument&) {
                lineStartPos += line.length() + 1;
                continue;
            }

            size_t tagEndPos = lineStartPos + cleanLine.length();
            size_t contentStartPos = content.find('\n', tagEndPos);
            if (contentStartPos == std::string::npos) {
                lineStartPos += line.length() + 1;
                continue;
            }
            contentStartPos++;

            // Use bounded delimiter search (stops at next tag)
            size_t delimiterPos = findDelimiter(contentStartPos, lineStartPos);
            if (delimiterPos == std::string::npos) {
                lineStartPos += line.length() + 1;
                continue;
            }

            std::string blockContent = content.substr(contentStartPos, delimiterPos - contentStartPos);
            blockContent = trim(blockContent);

            // Skip empty blocks
            if (blockContent.empty()) {
                lineStartPos += line.length() + 1;
                continue;
            }

            int lineNum = getLineNumber(content, lineStartPos);

            ContentBlock block;
            block.type = type;
            block.category = category;
            block.content = blockContent;
            block.sourceFile = sourceFile;
            block.lineNumber = lineNum;

            blocks.push_back(block);

            if (isExplicitCategory) {
                std::cout << "[ContentBlockExtractor] Found " << blockTypeToString(type)
                          << " block (explicit category: '" << category << "') at line " << lineNum << std::endl;
            } else {
                std::cout << "[ContentBlockExtractor] Found " << blockTypeToString(type)
                          << " block (folder category: '" << defaultCategory << "') at line " << lineNum << std::endl;
            }
        }

        lineStartPos += line.length() + 1; // +1 for \n consumed by getline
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
