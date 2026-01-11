#include "google_auth_manager.h"
#include <fstream>
#include <iostream>
#include <ctime>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#else
#include <unistd.h>
#include <pwd.h>
#endif

namespace studycenter {

bool OAuthTokens::isExpired() const {
    return secondsUntilExpiry() <= 0;
}

int OAuthTokens::secondsUntilExpiry() const {
    auto now = std::chrono::system_clock::now();
    auto expiry = issuedAt + std::chrono::seconds(expiresIn);
    auto remaining = std::chrono::duration_cast<std::chrono::seconds>(expiry - now);
    return static_cast<int>(remaining.count());
}

GoogleAuthManager::GoogleAuthManager() {
    // Get home directory
    std::string homeDir;

#ifdef _WIN32
    char homeDrive[MAX_PATH];
    char homePath[MAX_PATH];
    if (GetEnvironmentVariableA("HOMEDRIVE", homeDrive, MAX_PATH) &&
        GetEnvironmentVariableA("HOMEPATH", homePath, MAX_PATH)) {
        homeDir = std::string(homeDrive) + std::string(homePath);
    }
#else
    const char* home = getenv("HOME");
    if (home) {
        homeDir = home;
    } else {
        struct passwd* pw = getpwuid(getuid());
        if (pw) {
            homeDir = pw->pw_dir;
        }
    }
#endif

    if (homeDir.empty()) {
        throw std::runtime_error("Could not determine home directory");
    }

    configDir_ = std::filesystem::path(homeDir) / ".studycenter";
    tokenFile_ = configDir_ / "google_tokens.json";

    ensureConfigDirectory();
}

bool GoogleAuthManager::saveTokens(const OAuthTokens& tokens) {
    try {
        ensureConfigDirectory();

        nlohmann::json json = tokensToJson(tokens);

        std::ofstream file(tokenFile_);
        if (!file.is_open()) {
            std::cerr << "[GoogleAuthManager] Failed to open token file for writing: "
                      << tokenFile_ << std::endl;
            return false;
        }

        file << json.dump(2);
        file.close();

        std::cout << "[GoogleAuthManager] Tokens saved successfully" << std::endl;
        return true;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleAuthManager] Error saving tokens: " << e.what() << std::endl;
        return false;
    }
}

std::optional<OAuthTokens> GoogleAuthManager::loadTokens() {
    try {
        if (!std::filesystem::exists(tokenFile_)) {
            std::cout << "[GoogleAuthManager] No token file found" << std::endl;
            return std::nullopt;
        }

        std::ifstream file(tokenFile_);
        if (!file.is_open()) {
            std::cerr << "[GoogleAuthManager] Failed to open token file for reading" << std::endl;
            return std::nullopt;
        }

        nlohmann::json json;
        file >> json;
        file.close();

        OAuthTokens tokens = tokensFromJson(json);

        std::cout << "[GoogleAuthManager] Tokens loaded successfully" << std::endl;
        return tokens;

    } catch (const std::exception& e) {
        std::cerr << "[GoogleAuthManager] Error loading tokens: " << e.what() << std::endl;
        return std::nullopt;
    }
}

bool GoogleAuthManager::isAuthenticated() {
    auto tokens = loadTokens();
    if (!tokens.has_value()) {
        return false;
    }

    // Check if token is expired (with 60 second buffer)
    if (tokens->secondsUntilExpiry() <= 60) {
        std::cout << "[GoogleAuthManager] Token expired or expiring soon" << std::endl;
        return false;
    }

    return true;
}

std::optional<std::string> GoogleAuthManager::getAccessToken() {
    auto tokens = loadTokens();
    if (!tokens.has_value()) {
        return std::nullopt;
    }

    // Check expiry
    if (tokens->isExpired()) {
        std::cout << "[GoogleAuthManager] Access token expired" << std::endl;
        return std::nullopt;
    }

    return tokens->accessToken;
}

void GoogleAuthManager::clearTokens() {
    try {
        if (std::filesystem::exists(tokenFile_)) {
            std::filesystem::remove(tokenFile_);
            std::cout << "[GoogleAuthManager] Tokens cleared" << std::endl;
        }
    } catch (const std::exception& e) {
        std::cerr << "[GoogleAuthManager] Error clearing tokens: " << e.what() << std::endl;
    }
}

std::filesystem::path GoogleAuthManager::getTokenStoragePath() const {
    return tokenFile_;
}

void GoogleAuthManager::ensureConfigDirectory() {
    if (!std::filesystem::exists(configDir_)) {
        try {
            std::filesystem::create_directories(configDir_);
            std::cout << "[GoogleAuthManager] Created config directory: "
                      << configDir_ << std::endl;
        } catch (const std::exception& e) {
            std::cerr << "[GoogleAuthManager] Failed to create config directory: "
                      << e.what() << std::endl;
        }
    }
}

nlohmann::json GoogleAuthManager::tokensToJson(const OAuthTokens& tokens) const {
    // Convert time_point to timestamp
    auto timestamp = std::chrono::system_clock::to_time_t(tokens.issuedAt);

    return nlohmann::json{
        {"access_token", tokens.accessToken},
        {"refresh_token", tokens.refreshToken},
        {"token_type", tokens.tokenType},
        {"expires_in", tokens.expiresIn},
        {"scope", tokens.scope},
        {"issued_at", timestamp}
    };
}

OAuthTokens GoogleAuthManager::tokensFromJson(const nlohmann::json& json) const {
    OAuthTokens tokens;

    tokens.accessToken = json.value("access_token", "");
    tokens.refreshToken = json.value("refresh_token", "");
    tokens.tokenType = json.value("token_type", "Bearer");
    tokens.expiresIn = json.value("expires_in", 3600);
    tokens.scope = json.value("scope", "");

    // Convert timestamp to time_point
    std::time_t timestamp = json.value("issued_at", 0);
    tokens.issuedAt = std::chrono::system_clock::from_time_t(timestamp);

    return tokens;
}

} // namespace studycenter
