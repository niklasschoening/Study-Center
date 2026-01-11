#pragma once

#include <string>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <chrono>

namespace studycenter {

/**
 * @brief OAuth token data structure
 */
struct OAuthTokens {
    std::string accessToken;
    std::string refreshToken;
    std::string tokenType;         // Usually "Bearer"
    int expiresIn;                 // Seconds until expiry
    std::string scope;             // Granted scopes
    std::chrono::system_clock::time_point issuedAt;

    /**
     * @brief Check if access token is expired
     */
    bool isExpired() const;

    /**
     * @brief Get remaining seconds until expiry
     */
    int secondsUntilExpiry() const;
};

/**
 * @brief Google OAuth token manager
 *
 * Manages OAuth 2.0 tokens for Google API access.
 * Stores tokens in ~/.studycenter/google_tokens.json
 * Handles token validation and expiry checking.
 */
class GoogleAuthManager {
public:
    GoogleAuthManager();
    ~GoogleAuthManager() = default;

    // Delete copy constructor/assignment
    GoogleAuthManager(const GoogleAuthManager&) = delete;
    GoogleAuthManager& operator=(const GoogleAuthManager&) = delete;

    /**
     * @brief Save OAuth tokens to storage
     *
     * @param tokens OAuth token data
     * @return true if saved successfully
     */
    bool saveTokens(const OAuthTokens& tokens);

    /**
     * @brief Load OAuth tokens from storage
     *
     * @return Optional tokens (empty if not found or invalid)
     */
    std::optional<OAuthTokens> loadTokens();

    /**
     * @brief Check if user is authenticated
     *
     * @return true if valid tokens exist
     */
    bool isAuthenticated();

    /**
     * @brief Get current access token
     *
     * @return Optional access token (empty if not authenticated)
     */
    std::optional<std::string> getAccessToken();

    /**
     * @brief Clear stored tokens (logout)
     */
    void clearTokens();

    /**
     * @brief Get token storage file path
     */
    std::filesystem::path getTokenStoragePath() const;

private:
    /**
     * @brief Ensure config directory exists
     */
    void ensureConfigDirectory();

    /**
     * @brief Serialize tokens to JSON
     */
    nlohmann::json tokensToJson(const OAuthTokens& tokens) const;

    /**
     * @brief Deserialize tokens from JSON
     */
    OAuthTokens tokensFromJson(const nlohmann::json& json) const;

    std::filesystem::path configDir_;
    std::filesystem::path tokenFile_;
};

} // namespace studycenter
