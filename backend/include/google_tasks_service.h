#pragma once

#include "task_extractor.h"
#include <string>
#include <vector>
#include <optional>
#include <nlohmann/json.hpp>

namespace studycenter {

/**
 * @brief Google Tasks API service
 *
 * Handles uploading tasks to Google Tasks using the Tasks API v1.
 * Requires OAuth 2.0 authentication.
 */
class GoogleTasksService {
public:
    /**
     * @brief Construct tasks service with access token
     *
     * @param accessToken OAuth 2.0 access token
     */
    explicit GoogleTasksService(const std::string& accessToken);

    ~GoogleTasksService() = default;

    // Delete copy constructor/assignment
    GoogleTasksService(const GoogleTasksService&) = delete;
    GoogleTasksService& operator=(const GoogleTasksService&) = delete;

    /**
     * @brief Upload a task to Google Tasks
     *
     * @param task Task to upload
     * @param listId Task list ID (default: "@default")
     * @return Optional task ID from Google Tasks (empty on failure)
     */
    std::optional<std::string> uploadTask(
        const Task& task,
        const std::string& listId = "@default"
    );

    /**
     * @brief Upload multiple tasks to Google Tasks
     *
     * @param tasks Tasks to upload
     * @param listId Task list ID (default: "@default")
     * @return Number of successfully uploaded tasks
     */
    int uploadTasks(
        const std::vector<Task>& tasks,
        const std::string& listId = "@default"
    );

    /**
     * @brief Fetch tasks from Google Tasks
     *
     * @param listId Task list ID (default: "@default")
     * @return Vector of task IDs and titles
     */
    std::vector<std::pair<std::string, std::string>> fetchTasks(
        const std::string& listId = "@default"
    );

    /**
     * @brief Update task status in Google Tasks
     *
     * @param taskId Google Tasks task ID
     * @param completed Completion status
     * @param listId Task list ID (default: "@default")
     * @return true if updated successfully
     */
    bool updateTaskStatus(
        const std::string& taskId,
        bool completed,
        const std::string& listId = "@default"
    );

    /**
     * @brief Delete a task from Google Tasks
     *
     * @param taskId Google Tasks task ID
     * @param listId Task list ID (default: "@default")
     * @return true if deleted successfully
     */
    bool deleteTask(
        const std::string& taskId,
        const std::string& listId = "@default"
    );

private:
    /**
     * @brief Convert Task to Google Tasks JSON format
     *
     * @param task Task to convert
     * @return JSON object for Google Tasks API
     */
    nlohmann::json taskToGoogleFormat(const Task& task) const;

    /**
     * @brief Make HTTP request to Google Tasks API
     *
     * @param method HTTP method (GET, POST, PUT, PATCH, DELETE)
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
     * @brief Format due date for Google Tasks API
     *
     * @param dueDate Due date string (YYYY-MM-DD)
     * @return RFC 3339 format (YYYY-MM-DDTHH:MM:SS.000Z)
     */
    std::string formatDueDate(const std::string& dueDate) const;

    std::string accessToken_;
    static constexpr const char* API_BASE_URL = "tasks.googleapis.com";
};

} // namespace studycenter
