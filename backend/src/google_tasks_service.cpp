#include "google_tasks_service.h"
#include <httplib.h>
#include <iostream>
#include <sstream>
#include <iomanip>

namespace studycenter {

GoogleTasksService::GoogleTasksService(const std::string& accessToken)
    : accessToken_(accessToken)
{
}

std::optional<std::string> GoogleTasksService::uploadTask(
    const Task& task,
    const std::string& listId
) {
    try {
        // Convert task to Google Tasks format
        nlohmann::json taskJson = taskToGoogleFormat(task);

        // Make API call
        std::string endpoint = "/tasks/v1/lists/" + listId + "/tasks";
        auto response = makeApiCall("POST", endpoint, taskJson.dump());

        if (!response.has_value()) {
            std::cerr << "[GoogleTasks] Failed to upload task: " << task.title << std::endl;
            return std::nullopt;
        }

        // Parse response to get task ID
        try {
            auto responseJson = nlohmann::json::parse(response.value());
            if (responseJson.contains("id")) {
                std::string taskId = responseJson["id"];
                std::cout << "[GoogleTasks] Successfully uploaded task: " << task.title
                          << " (ID: " << taskId << ")" << std::endl;
                return taskId;
            }
        } catch (const std::exception& e) {
            std::cerr << "[GoogleTasks] Failed to parse response: " << e.what() << std::endl;
        }

        return std::nullopt;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleTasks] Error uploading task: " << e.what() << std::endl;
        return std::nullopt;
    }
}

int GoogleTasksService::uploadTasks(
    const std::vector<Task>& tasks,
    const std::string& listId
) {
    int successCount = 0;

    for (const auto& task : tasks) {
        auto taskId = uploadTask(task, listId);
        if (taskId.has_value()) {
            successCount++;
        }
    }

    std::cout << "[GoogleTasks] Uploaded " << successCount << "/" << tasks.size()
              << " tasks successfully" << std::endl;

    return successCount;
}

std::vector<std::pair<std::string, std::string>> GoogleTasksService::fetchTasks(
    const std::string& listId
) {
    std::vector<std::pair<std::string, std::string>> results;

    try {
        std::string endpoint = "/tasks/v1/lists/" + listId + "/tasks";
        auto response = makeApiCall("GET", endpoint);

        if (!response.has_value()) {
            std::cerr << "[GoogleTasks] Failed to fetch tasks" << std::endl;
            return results;
        }

        // Parse response
        auto responseJson = nlohmann::json::parse(response.value());
        if (responseJson.contains("items")) {
            for (const auto& item : responseJson["items"]) {
                std::string taskId = item.value("id", "");
                std::string title = item.value("title", "");
                results.emplace_back(taskId, title);
            }
        }

        std::cout << "[GoogleTasks] Fetched " << results.size() << " tasks" << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleTasks] Error fetching tasks: " << e.what() << std::endl;
    }

    return results;
}

bool GoogleTasksService::updateTaskStatus(
    const std::string& taskId,
    bool completed,
    const std::string& listId
) {
    try {
        nlohmann::json updateJson = {
            {"status", completed ? "completed" : "needsAction"}
        };

        std::string endpoint = "/tasks/v1/lists/" + listId + "/tasks/" + taskId;
        auto response = makeApiCall("PATCH", endpoint, updateJson.dump());

        if (response.has_value()) {
            std::cout << "[GoogleTasks] Successfully updated task status: " << taskId
                      << " -> " << (completed ? "completed" : "needsAction") << std::endl;
            return true;
        }

        return false;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleTasks] Error updating task status: " << e.what() << std::endl;
        return false;
    }
}

bool GoogleTasksService::deleteTask(
    const std::string& taskId,
    const std::string& listId
) {
    try {
        std::string endpoint = "/tasks/v1/lists/" + listId + "/tasks/" + taskId;
        auto response = makeApiCall("DELETE", endpoint);

        if (response.has_value()) {
            std::cout << "[GoogleTasks] Successfully deleted task: " << taskId << std::endl;
            return true;
        }

        return false;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleTasks] Error deleting task: " << e.what() << std::endl;
        return false;
    }
}

nlohmann::json GoogleTasksService::taskToGoogleFormat(const Task& task) const {
    nlohmann::json googleTask;

    // Title (required)
    googleTask["title"] = task.title;

    // Notes (description + source file)
    std::string notes = task.description;
    if (!task.sourceFile.empty()) {
        if (!notes.empty()) {
            notes += "\n\n";
        }
        notes += "Quelle: " + task.sourceFile;
    }
    if (!notes.empty()) {
        googleTask["notes"] = notes;
    }

    // Due date (RFC 3339 format)
    if (!task.dueDate.empty()) {
        googleTask["due"] = formatDueDate(task.dueDate);
    }

    // Status (needsAction or completed)
    googleTask["status"] = task.completed ? "completed" : "needsAction";

    return googleTask;
}

std::optional<std::string> GoogleTasksService::makeApiCall(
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
        } else if (method == "PATCH") {
            res = client.Patch(endpoint.c_str(), headers, body, "application/json");
        } else if (method == "DELETE") {
            res = client.Delete(endpoint.c_str(), headers);
        } else {
            std::cerr << "[GoogleTasks] Unsupported HTTP method: " << method << std::endl;
            return std::nullopt;
        }

        // Check result
        if (!res) {
            std::cerr << "[GoogleTasks] HTTP request failed: " << httplib::to_string(res.error()) << std::endl;
            return std::nullopt;
        }

        // Check status code
        if (res->status < 200 || res->status >= 300) {
            std::cerr << "[GoogleTasks] API error: " << res->status << std::endl;
            std::cerr << "[GoogleTasks] Response: " << res->body << std::endl;
            return std::nullopt;
        }

        // For DELETE, empty response is success
        if (method == "DELETE") {
            return std::string("{}");
        }

        return res->body;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleTasks] Exception in makeApiCall: " << e.what() << std::endl;
        return std::nullopt;
    }
}

std::string GoogleTasksService::formatDueDate(const std::string& dueDate) const {
    // Input: YYYY-MM-DD
    // Output: YYYY-MM-DDTHH:MM:SS.000Z (RFC 3339)

    // Use midnight UTC as default time
    return dueDate + "T00:00:00.000Z";
}

} // namespace studycenter
