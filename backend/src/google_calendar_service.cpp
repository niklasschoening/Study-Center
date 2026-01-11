#include "google_calendar_service.h"
#include <httplib.h>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <regex>

namespace studycenter {

GoogleCalendarService::GoogleCalendarService(const std::string& accessToken)
    : accessToken_(accessToken)
    , timezone_("Europe/Berlin") // Default timezone
{
}

void GoogleCalendarService::setTimezone(const std::string& timezone) {
    timezone_ = timezone;
}

std::optional<std::string> GoogleCalendarService::uploadEvent(
    const Event& event,
    const std::string& calendarId
) {
    try {
        // Convert event to Google Calendar format
        nlohmann::json eventJson = eventToGoogleFormat(event);

        // Make API call
        std::string endpoint = "/calendar/v3/calendars/" + calendarId + "/events";
        auto response = makeApiCall("POST", endpoint, eventJson.dump());

        if (!response.has_value()) {
            std::cerr << "[GoogleCalendar] Failed to upload event: " << event.title << std::endl;
            return std::nullopt;
        }

        // Parse response to get event ID
        try {
            auto responseJson = nlohmann::json::parse(response.value());
            if (responseJson.contains("id")) {
                std::string eventId = responseJson["id"];
                std::cout << "[GoogleCalendar] Successfully uploaded event: " << event.title
                          << " (ID: " << eventId << ")" << std::endl;
                return eventId;
            }
        } catch (const std::exception& e) {
            std::cerr << "[GoogleCalendar] Failed to parse response: " << e.what() << std::endl;
        }

        return std::nullopt;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleCalendar] Error uploading event: " << e.what() << std::endl;
        return std::nullopt;
    }
}

int GoogleCalendarService::uploadEvents(
    const std::vector<Event>& events,
    const std::string& calendarId
) {
    int successCount = 0;

    for (const auto& event : events) {
        auto eventId = uploadEvent(event, calendarId);
        if (eventId.has_value()) {
            successCount++;
        }
    }

    std::cout << "[GoogleCalendar] Uploaded " << successCount << "/" << events.size()
              << " events successfully" << std::endl;

    return successCount;
}

std::vector<std::pair<std::string, std::string>> GoogleCalendarService::fetchEvents(
    const std::string& startDate,
    const std::string& endDate,
    const std::string& calendarId
) {
    std::vector<std::pair<std::string, std::string>> results;

    try {
        // Build query parameters
        std::string endpoint = "/calendar/v3/calendars/" + calendarId + "/events";
        endpoint += "?timeMin=" + startDate + "T00:00:00Z";
        endpoint += "&timeMax=" + endDate + "T23:59:59Z";
        endpoint += "&singleEvents=true";
        endpoint += "&orderBy=startTime";

        auto response = makeApiCall("GET", endpoint);

        if (!response.has_value()) {
            std::cerr << "[GoogleCalendar] Failed to fetch events" << std::endl;
            return results;
        }

        // Parse response
        auto responseJson = nlohmann::json::parse(response.value());
        if (responseJson.contains("items")) {
            for (const auto& item : responseJson["items"]) {
                std::string eventId = item.value("id", "");
                std::string summary = item.value("summary", "");
                results.emplace_back(eventId, summary);
            }
        }

        std::cout << "[GoogleCalendar] Fetched " << results.size() << " events" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleCalendar] Error fetching events: " << e.what() << std::endl;
    }

    return results;
}

bool GoogleCalendarService::deleteEvent(
    const std::string& eventId,
    const std::string& calendarId
) {
    try {
        std::string endpoint = "/calendar/v3/calendars/" + calendarId + "/events/" + eventId;
        auto response = makeApiCall("DELETE", endpoint);

        if (response.has_value()) {
            std::cout << "[GoogleCalendar] Successfully deleted event: " << eventId << std::endl;
            return true;
        }

        return false;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleCalendar] Error deleting event: " << e.what() << std::endl;
        return false;
    }
}

nlohmann::json GoogleCalendarService::eventToGoogleFormat(const Event& event) const {
    nlohmann::json googleEvent;

    // Summary (title)
    googleEvent["summary"] = event.title;

    // Description (include source file and original description)
    std::string description = event.description;
    if (!event.sourceFile.empty()) {
        if (!description.empty()) {
            description += "\n\n";
        }
        description += "Quelle: " + event.sourceFile;
    }
    googleEvent["description"] = description;

    // Location
    if (!event.location.empty()) {
        googleEvent["location"] = event.location;
    }

    // Start time
    std::string startDateTime = formatDateTime(event.dateTime);
    googleEvent["start"]["dateTime"] = startDateTime;
    googleEvent["start"]["timeZone"] = timezone_;

    // End time
    std::string endDateTime;
    if (!event.endTime.empty()) {
        // Use provided end time
        std::string datePrefix = event.dateTime.substr(0, 10); // YYYY-MM-DD
        endDateTime = datePrefix + "T" + event.endTime + ":00";
    } else if (event.durationMinutes > 0) {
        // Calculate end time from duration
        endDateTime = calculateEndTime(startDateTime, event.durationMinutes);
    } else {
        // Default: 1 hour duration
        endDateTime = calculateEndTime(startDateTime, 60);
    }
    googleEvent["end"]["dateTime"] = endDateTime;
    googleEvent["end"]["timeZone"] = timezone_;

    return googleEvent;
}

std::optional<std::string> GoogleCalendarService::makeApiCall(
    const std::string& method,
    const std::string& endpoint,
    const std::string& body
) {
    try {
        // Create HTTPS client
        httplib::SSLClient client(API_BASE_URL);
        client.set_connection_timeout(10, 0); // 10 seconds

        // Set headers
        httplib::Headers headers = {
            {"Authorization", "Bearer " + accessToken_},
            {"Content-Type", "application/json"},
            {"Accept", "application/json"}
        };

        // Make request
        httplib::Result res;
        if (method == "GET") {
            res = client.Get(endpoint.c_str(), headers);
        } else if (method == "POST") {
            res = client.Post(endpoint.c_str(), headers, body, "application/json");
        } else if (method == "DELETE") {
            res = client.Delete(endpoint.c_str(), headers);
        } else {
            std::cerr << "[GoogleCalendar] Unsupported HTTP method: " << method << std::endl;
            return std::nullopt;
        }

        // Check result
        if (!res) {
            std::cerr << "[GoogleCalendar] HTTP request failed: " << httplib::to_string(res.error()) << std::endl;
            return std::nullopt;
        }

        // Check status code
        if (res->status < 200 || res->status >= 300) {
            std::cerr << "[GoogleCalendar] API error: " << res->status << std::endl;
            std::cerr << "[GoogleCalendar] Response: " << res->body << std::endl;
            return std::nullopt;
        }

        return res->body;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleCalendar] Exception in makeApiCall: " << e.what() << std::endl;
        return std::nullopt;
    }
}

std::string GoogleCalendarService::calculateEndTime(
    const std::string& dateTime,
    int durationMinutes
) const {
    // Simple implementation: parse ISO datetime and add minutes
    // Format: YYYY-MM-DDTHH:MM:SS

    try {
        std::regex dtRegex(R"((\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2}):(\d{2}))");
        std::smatch match;

        if (!std::regex_match(dateTime, match, dtRegex)) {
            // If parsing fails, just add duration to the string (not ideal but safe)
            std::cerr << "[GoogleCalendar] Failed to parse datetime: " << dateTime << std::endl;
            return dateTime;
        }

        int year = std::stoi(match[1]);
        int month = std::stoi(match[2]);
        int day = std::stoi(match[3]);
        int hour = std::stoi(match[4]);
        int minute = std::stoi(match[5]);
        int second = std::stoi(match[6]);

        // Add duration
        minute += durationMinutes;

        // Handle overflow
        while (minute >= 60) {
            minute -= 60;
            hour++;
        }
        while (hour >= 24) {
            hour -= 24;
            day++;
            // Note: Not handling month/year overflow for simplicity
            // Google Calendar API will handle edge cases
        }

        // Format back to ISO 8601
        std::ostringstream oss;
        oss << std::setfill('0')
            << std::setw(4) << year << "-"
            << std::setw(2) << month << "-"
            << std::setw(2) << day << "T"
            << std::setw(2) << hour << ":"
            << std::setw(2) << minute << ":"
            << std::setw(2) << second;

        return oss.str();

    } catch (const std::exception& e) {
        std::cerr << "[GoogleCalendar] Error calculating end time: " << e.what() << std::endl;
        return dateTime;
    }
}

std::string GoogleCalendarService::formatDateTime(const std::string& dateTime) const {
    // Input formats:
    // - "YYYY-MM-DD HH:MM" -> "YYYY-MM-DDTHH:MM:SS"
    // - "YYYY-MM-DD" -> "YYYY-MM-DDT00:00:00"

    std::string formatted = dateTime;

    // Check if time is included
    if (formatted.find(' ') != std::string::npos) {
        // Replace space with 'T'
        formatted[formatted.find(' ')] = 'T';
        // Add seconds if not present
        if (formatted.length() == 16) { // YYYY-MM-DDTHH:MM
            formatted += ":00";
        }
    } else {
        // Date only - add default time
        formatted += "T00:00:00";
    }

    return formatted;
}

} // namespace studycenter
