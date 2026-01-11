#pragma once

#include "event_extractor.h"
#include <string>
#include <vector>
#include <optional>
#include <nlohmann/json.hpp>

namespace studycenter {

/**
 * @brief Google Calendar API service
 *
 * Handles uploading events to Google Calendar using the Calendar API v3.
 * Requires OAuth 2.0 authentication.
 */
class GoogleCalendarService {
public:
    /**
     * @brief Construct calendar service with access token
     *
     * @param accessToken OAuth 2.0 access token
     */
    explicit GoogleCalendarService(const std::string& accessToken);

    ~GoogleCalendarService() = default;

    // Delete copy constructor/assignment
    GoogleCalendarService(const GoogleCalendarService&) = delete;
    GoogleCalendarService& operator=(const GoogleCalendarService&) = delete;

    /**
     * @brief Upload an event to Google Calendar
     *
     * @param event Event to upload
     * @param calendarId Calendar ID (default: "primary")
     * @return Optional event ID from Google Calendar (empty on failure)
     */
    std::optional<std::string> uploadEvent(
        const Event& event,
        const std::string& calendarId = "primary"
    );

    /**
     * @brief Upload multiple events to Google Calendar
     *
     * @param events Events to upload
     * @param calendarId Calendar ID (default: "primary")
     * @return Number of successfully uploaded events
     */
    int uploadEvents(
        const std::vector<Event>& events,
        const std::string& calendarId = "primary"
    );

    /**
     * @brief Fetch events from Google Calendar
     *
     * @param startDate Start date (ISO 8601 format)
     * @param endDate End date (ISO 8601 format)
     * @param calendarId Calendar ID (default: "primary")
     * @return Vector of event IDs and summaries
     */
    std::vector<std::pair<std::string, std::string>> fetchEvents(
        const std::string& startDate,
        const std::string& endDate,
        const std::string& calendarId = "primary"
    );

    /**
     * @brief Delete an event from Google Calendar
     *
     * @param eventId Google Calendar event ID
     * @param calendarId Calendar ID (default: "primary")
     * @return true if deleted successfully
     */
    bool deleteEvent(
        const std::string& eventId,
        const std::string& calendarId = "primary"
    );

    /**
     * @brief Set timezone for calendar events
     *
     * @param timezone IANA timezone (e.g., "Europe/Berlin")
     */
    void setTimezone(const std::string& timezone);

private:
    /**
     * @brief Convert Event to Google Calendar JSON format
     *
     * @param event Event to convert
     * @return JSON object for Google Calendar API
     */
    nlohmann::json eventToGoogleFormat(const Event& event) const;

    /**
     * @brief Make HTTP request to Google Calendar API
     *
     * @param method HTTP method (GET, POST, DELETE)
     * @param endpoint API endpoint (relative to base URL)
     * @param body Request body (empty for GET/DELETE)
     * @return Optional response body (empty on failure)
     */
    std::optional<std::string> makeApiCall(
        const std::string& method,
        const std::string& endpoint,
        const std::string& body = ""
    );

    /**
     * @brief Calculate end time from start time and duration
     *
     * @param dateTime Start date/time (ISO format)
     * @param durationMinutes Duration in minutes
     * @return End date/time (ISO format)
     */
    std::string calculateEndTime(
        const std::string& dateTime,
        int durationMinutes
    ) const;

    /**
     * @brief Format datetime for Google Calendar API
     *
     * @param dateTime DateTime string (YYYY-MM-DD or YYYY-MM-DD HH:MM)
     * @return ISO 8601 format (YYYY-MM-DDTHH:MM:SS)
     */
    std::string formatDateTime(const std::string& dateTime) const;

    std::string accessToken_;
    std::string timezone_;
    static constexpr const char* API_BASE_URL = "www.googleapis.com";
};

} // namespace studycenter
