#include "event_extractor.h"
#include "file_scanner.h"
#include <regex>
#include <sstream>
#include <random>
#include <iostream>

namespace studycenter {

std::vector<Event> EventExtractor::extractFromVault(const std::filesystem::path& vaultPath) {
    std::vector<Event> events;

    // Scan vault for all files
    FileScanner scanner;
    auto files = scanner.scanVault(vaultPath);

    // Parse each file and extract events
    MarkdownParser parser;
    ContentBlockExtractor extractor;

    for (const auto& file : files) {
        try {
            auto doc = parser.parse(vaultPath / file.path);
            auto blocks = extractor.extract(doc, file.path.string());

            // Filter for EVENT blocks and convert to Event objects
            for (const auto& block : blocks) {
                if (block.type == BlockType::EVENT) {
                    auto event = extractFromBlock(block);
                    events.push_back(event);
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[EventExtractor] Error parsing " << file.path
                      << ": " << e.what() << std::endl;
        }
    }

    std::cout << "[EventExtractor] Extracted " << events.size()
              << " events from vault" << std::endl;

    return events;
}

std::vector<Event> EventExtractor::extractFromBlocks(const std::vector<ContentBlock>& blocks) {
    std::vector<Event> events;

    for (const auto& block : blocks) {
        if (block.type == BlockType::EVENT) {
            auto event = extractFromBlock(block);
            events.push_back(event);
        }
    }

    return events;
}

Event EventExtractor::extractFromBlock(const ContentBlock& block) {
    Event event;

    event.id = generateEventId();
    event.category = block.category;
    event.sourceFile = block.sourceFile;
    event.lineNumber = block.lineNumber;

    // Parse the content
    auto parsed = parseEventContent(block.content);

    event.title = parsed.title;
    event.description = parsed.description;
    event.dateTime = parsed.dateTime;
    event.endTime = parsed.endTime;
    event.durationMinutes = parsed.durationMinutes;
    event.location = parsed.location;

    std::cout << "[EventExtractor] Extracted event: \"" << event.title
              << "\" (category: " << event.category
              << ", date: " << event.dateTime << ")" << std::endl;

    return event;
}

EventExtractor::ParsedEventContent EventExtractor::parseEventContent(const std::string& content) {
    ParsedEventContent result;
    result.durationMinutes = 0;

    std::istringstream stream(content);
    std::string line;
    std::vector<std::string> lines;

    // Collect all lines
    while (std::getline(stream, line)) {
        lines.push_back(line);
    }

    // First, try to find "Datum:" line format (new format)
    std::regex datumRegex(R"(Datum:\s*(\d{4}-\d{2}-\d{2}(?:T\d{2}:\d{2})?))");
    std::regex dauerRegex(R"(Dauer:\s*(\d+)\s*(?:Minuten|Min|min|m))");
    bool foundDatum = false;

    for (const auto& l : lines) {
        std::smatch match;
        if (std::regex_search(l, match, datumRegex)) {
            result.dateTime = match[1].str();
            // Replace T with space for consistency
            size_t tPos = result.dateTime.find('T');
            if (tPos != std::string::npos) {
                result.dateTime[tPos] = ' ';
            }
            foundDatum = true;
        }
        if (std::regex_search(l, match, dauerRegex)) {
            result.durationMinutes = std::stoi(match[1].str());
        }
    }

    // Extract title from first line (often **Title** format)
    if (!lines.empty()) {
        std::string firstLine = trim(lines[0]);
        // Remove markdown bold markers
        if (firstLine.length() >= 4 && firstLine.substr(0, 2) == "**" &&
            firstLine.substr(firstLine.length() - 2) == "**") {
            result.title = firstLine.substr(2, firstLine.length() - 4);
        } else {
            result.title = firstLine;
        }
    }

    // If no "Datum:" format found, try old @-format
    if (!foundDatum && !lines.empty()) {
        auto dateTimeOpt = extractDateTime(lines[0]);
        if (dateTimeOpt) {
            result.dateTime = *dateTimeOpt;

            // Remove datetime from title
            size_t atPos = lines[0].find('@');
            if (atPos != std::string::npos) {
                result.title = trim(lines[0].substr(0, atPos));

                // Get remaining part after @ to check for duration or time range
                std::string afterAt = lines[0].substr(atPos);

                // Check for time range (14:00-16:00)
                auto timeRange = extractTimeRange(afterAt);
                if (timeRange) {
                    result.endTime = timeRange->endTime;
                    result.durationMinutes = timeRange->durationMinutes;
                } else {
                    // Check for duration (+2h, +90m)
                    result.durationMinutes = extractDuration(afterAt);
                }
            }
        }
    }

    // Build description from remaining content (excluding Datum/Dauer lines)
    std::ostringstream descStream;
    bool first = true;
    for (size_t i = 1; i < lines.size(); i++) {
        std::string l = trim(lines[i]);
        if (l.empty()) continue;
        if (l.find("Datum:") != std::string::npos) continue;
        if (l.find("Dauer:") != std::string::npos) continue;

        if (!first) {
            descStream << "\n";
        }
        descStream << l;
        first = false;
    }

    result.description = descStream.str();

    return result;
}

std::string EventExtractor::generateEventId() {
    // Simple UUID v4 generation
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

std::optional<std::string> EventExtractor::extractDateTime(const std::string& text) {
    // Match @YYYY-MM-DD HH:MM or @YYYY-MM-DD
    std::regex dateTimeRegex(R"(@(\d{4}-\d{2}-\d{2}(?:\s+\d{2}:\d{2})?))");
    std::smatch match;

    if (std::regex_search(text, match, dateTimeRegex)) {
        return match[1].str();
    }

    return std::nullopt;
}

int EventExtractor::extractDuration(const std::string& text) {
    int totalMinutes = 0;

    // Match +2h, +90m, +1h30m
    std::regex durationRegex(R"(\+(?:(\d+)h)?(?:(\d+)m)?)");
    std::smatch match;

    if (std::regex_search(text, match, durationRegex)) {
        if (match[1].matched) {
            int hours = std::stoi(match[1].str());
            totalMinutes += hours * 60;
        }
        if (match[2].matched) {
            int minutes = std::stoi(match[2].str());
            totalMinutes += minutes;
        }
    }

    return totalMinutes;
}

std::optional<EventExtractor::TimeRange> EventExtractor::extractTimeRange(const std::string& text) {
    // Match HH:MM-HH:MM
    std::regex timeRangeRegex(R"((\d{2}):(\d{2})-(\d{2}):(\d{2}))");
    std::smatch match;

    if (std::regex_search(text, match, timeRangeRegex)) {
        int startHour = std::stoi(match[1].str());
        int startMinute = std::stoi(match[2].str());
        int endHour = std::stoi(match[3].str());
        int endMinute = std::stoi(match[4].str());

        TimeRange range;
        range.endTime = match[3].str() + ":" + match[4].str();

        // Calculate duration
        int startTotalMinutes = startHour * 60 + startMinute;
        int endTotalMinutes = endHour * 60 + endMinute;
        range.durationMinutes = endTotalMinutes - startTotalMinutes;

        // Handle negative duration (crosses midnight)
        if (range.durationMinutes < 0) {
            range.durationMinutes += 24 * 60;
        }

        return range;
    }

    return std::nullopt;
}

std::string EventExtractor::trim(const std::string& str) {
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }

    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

} // namespace studycenter
