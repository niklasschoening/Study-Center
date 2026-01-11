#pragma once

#include "content_block_extractor.h"
#include "markdown_parser.h"
#include <string>
#include <vector>
#include <optional>

namespace studycenter {

/**
 * @brief Represents an event/appointment extracted from notes
 */
struct Event {
    std::string id;          // UUID
    std::string title;       // Event title (first line)
    std::string description; // Additional details
    std::string category;    // Category/subject (e.g., "Mathe")
    std::string dateTime;    // Date and time (ISO format "YYYY-MM-DD HH:MM" or "YYYY-MM-DD")
    std::string endTime;     // End time (optional, "HH:MM" or empty)
    int durationMinutes;     // Duration in minutes (0 if not specified)
    std::string location;    // Location (optional)
    std::string sourceFile;  // Source markdown file
    int lineNumber;          // Line number in source file
};

/**
 * @brief Extracts events/appointments from markdown notes
 *
 * Recognizes patterns like:
 * #Termin=Mathe
 * Klausur @2025-01-15 14:00 +2h
 * Raum A101
 * ----
 *
 * Or:
 * #Termin=Physik
 * Labor @2025-01-20 14:00-16:00
 * Physik-Gebäude
 * ----
 */
class EventExtractor {
public:
    EventExtractor() = default;
    ~EventExtractor() = default;

    // Delete copy constructor/assignment
    EventExtractor(const EventExtractor&) = delete;
    EventExtractor& operator=(const EventExtractor&) = delete;

    /**
     * @brief Extract all events from a vault
     *
     * @param vaultPath Path to vault root
     * @return Vector of extracted events
     */
    std::vector<Event> extractFromVault(const std::filesystem::path& vaultPath);

    /**
     * @brief Extract events from content blocks
     *
     * @param blocks Content blocks (filtered for EVENT type)
     * @return Vector of events
     */
    std::vector<Event> extractFromBlocks(const std::vector<ContentBlock>& blocks);

    /**
     * @brief Extract event from a single content block
     *
     * @param block Content block with type EVENT
     * @return Parsed event
     */
    Event extractFromBlock(const ContentBlock& block);

private:
    /**
     * @brief Parse event content to extract title, datetime, duration, location
     *
     * Recognizes:
     * - Title @2025-01-15 14:00 +2h
     * - Title @2025-01-15 14:00-16:00
     * - Title @2025-01-15
     */
    struct ParsedEventContent {
        std::string title;
        std::string description;
        std::string dateTime;      // ISO format
        std::string endTime;       // HH:MM or empty
        int durationMinutes;       // 0 if not specified
        std::string location;
    };

    ParsedEventContent parseEventContent(const std::string& content);

    /**
     * @brief Generate UUID for event
     */
    std::string generateEventId();

    /**
     * @brief Extract datetime from text
     *
     * Formats:
     * - @2025-01-15 14:00
     * - @2025-01-15
     */
    std::optional<std::string> extractDateTime(const std::string& text);

    /**
     * @brief Extract duration from text
     *
     * Formats:
     * - +2h (2 hours = 120 minutes)
     * - +90m (90 minutes)
     * - +1h30m (90 minutes)
     */
    int extractDuration(const std::string& text);

    /**
     * @brief Extract time range from text
     *
     * Format: 14:00-16:00
     * Returns end time and calculates duration
     */
    struct TimeRange {
        std::string endTime;
        int durationMinutes;
    };

    std::optional<TimeRange> extractTimeRange(const std::string& text);

    /**
     * @brief Trim whitespace
     */
    std::string trim(const std::string& str);
};

} // namespace studycenter
