#include "task_extractor.h"
#include "file_scanner.h"
#include <regex>
#include <sstream>
#include <random>
#include <iomanip>
#include <iostream>

namespace studycenter {

std::vector<Task> TaskExtractor::extractFromVault(const std::filesystem::path& vaultPath) {
    std::vector<Task> tasks;

    // Scan vault for all files
    FileScanner scanner;
    auto files = scanner.scanVault(vaultPath);

    // Parse each file and extract tasks
    MarkdownParser parser;
    ContentBlockExtractor extractor;

    for (const auto& file : files) {
        try {
            auto doc = parser.parse(vaultPath / file.path);
            auto blocks = extractor.extract(doc, file.path.string());

            // Filter for TASK blocks and convert to Task objects
            for (const auto& block : blocks) {
                if (block.type == BlockType::TASK) {
                    auto task = extractFromBlock(block);
                    tasks.push_back(task);
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[TaskExtractor] Error parsing " << file.path
                      << ": " << e.what() << std::endl;
        }
    }

    std::cout << "[TaskExtractor] Extracted " << tasks.size()
              << " tasks from vault" << std::endl;

    return tasks;
}

std::vector<Task> TaskExtractor::extractFromBlocks(const std::vector<ContentBlock>& blocks) {
    std::vector<Task> tasks;

    for (const auto& block : blocks) {
        if (block.type == BlockType::TASK) {
            auto task = extractFromBlock(block);
            tasks.push_back(task);
        }
    }

    return tasks;
}

Task TaskExtractor::extractFromBlock(const ContentBlock& block) {
    Task task;

    task.id = generateTaskId();
    task.category = block.category;
    task.sourceFile = block.sourceFile;
    task.lineNumber = block.lineNumber;

    // Parse the content
    auto parsed = parseTaskContent(block.content);

    task.title = parsed.title;
    task.description = parsed.description;
    task.completed = parsed.completed;
    task.dueDate = parsed.dueDate.value_or("");

    std::cout << "[TaskExtractor] Extracted task: \"" << task.title
              << "\" (category: " << task.category
              << ", completed: " << (task.completed ? "yes" : "no") << ")" << std::endl;

    return task;
}

TaskExtractor::ParsedTaskContent TaskExtractor::parseTaskContent(const std::string& content) {
    ParsedTaskContent result;
    result.completed = false;

    std::istringstream stream(content);
    std::string firstLine;
    std::getline(stream, firstLine);

    // Check for checkbox pattern: - [ ] or - [x]
    std::regex checkboxRegex(R"(^\s*-\s*\[([ xX])\]\s*(.+)$)");
    std::smatch match;

    if (std::regex_match(firstLine, match, checkboxRegex)) {
        // Has checkbox
        std::string checkboxState = match[1].str();
        std::string titleWithDate = match[2].str();

        result.completed = (checkboxState == "x" || checkboxState == "X");

        // Extract due date if present
        auto dueDate = extractDueDate(titleWithDate);
        if (dueDate) {
            result.dueDate = dueDate;

            // Remove date from title
            size_t datePos = titleWithDate.find('@');
            if (datePos != std::string::npos) {
                result.title = trim(titleWithDate.substr(0, datePos));
            } else {
                result.title = trim(titleWithDate);
            }
        } else {
            result.title = trim(titleWithDate);
        }
    } else {
        // No checkbox, just plain text
        auto dueDate = extractDueDate(firstLine);
        if (dueDate) {
            result.dueDate = dueDate;

            size_t datePos = firstLine.find('@');
            if (datePos != std::string::npos) {
                result.title = trim(firstLine.substr(0, datePos));
            } else {
                result.title = trim(firstLine);
            }
        } else {
            result.title = trim(firstLine);
        }
    }

    // Read remaining lines as description
    std::ostringstream descStream;
    std::string line;
    while (std::getline(stream, line)) {
        descStream << line << "\n";
    }

    std::string desc = descStream.str();
    if (!desc.empty()) {
        // Remove trailing newline
        if (desc.back() == '\n') {
            desc.pop_back();
        }
        result.description = trim(desc);
    }

    return result;
}

std::string TaskExtractor::generateTaskId() {
    // Simple UUID v4 generation (same as VaultManager)
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 15);

    const char* hex = "0123456789abcdef";
    std::string uuid = "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx";

    for (char& c : uuid) {
        if (c == 'x') {
            c = hex[dis(gen)];
        } else if (c == 'y') {
            c = hex[(dis(gen) & 0x3) | 0x8];
        }
    }

    return uuid;
}

std::optional<std::string> TaskExtractor::extractDueDate(const std::string& text) {
    // Match @YYYY-MM-DD format
    std::regex dateRegex(R"(@(\d{4}-\d{2}-\d{2}))");
    std::smatch match;

    if (std::regex_search(text, match, dateRegex)) {
        return match[1].str();
    }

    return std::nullopt;
}

std::string TaskExtractor::trim(const std::string& str) {
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }

    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

} // namespace studycenter
