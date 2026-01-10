#pragma once

#include <string>
#include <vector>
#include <filesystem>
#include <nlohmann/json.hpp>

namespace studycenter {

/**
 * @brief Vault configuration
 */
struct Vault {
    std::string id;           // Unique identifier (UUID)
    std::string name;         // Display name
    std::filesystem::path path;  // Absolute path to vault
    std::string created;      // Creation timestamp (ISO 8601)
};

/**
 * @brief Manages multiple Obsidian vaults
 *
 * Handles vault configuration persistence, CRUD operations,
 * and vault validation.
 */
class VaultManager {
public:
    /**
     * @brief Construct VaultManager
     * @param configPath Path to config file (default: ~/.studycenter/vaults.json)
     */
    explicit VaultManager(const std::filesystem::path& configPath = getDefaultConfigPath());

    ~VaultManager() = default;

    // Delete copy constructor/assignment
    VaultManager(const VaultManager&) = delete;
    VaultManager& operator=(const VaultManager&) = delete;

    /**
     * @brief Add a new vault
     *
     * @param name Display name for the vault
     * @param path Absolute path to vault directory
     * @return The created Vault object
     * @throws std::invalid_argument if path doesn't exist or is invalid
     * @throws std::runtime_error if vault already exists
     */
    Vault addVault(const std::string& name, const std::filesystem::path& path);

    /**
     * @brief Get all vaults
     */
    std::vector<Vault> listVaults() const;

    /**
     * @brief Remove a vault by ID
     *
     * @param id Vault ID to remove
     * @return true if vault was removed, false if not found
     */
    bool removeVault(const std::string& id);

    /**
     * @brief Get vault by ID
     *
     * @param id Vault ID
     * @return Vault object if found
     * @throws std::runtime_error if vault not found
     */
    Vault getVault(const std::string& id) const;

    /**
     * @brief Check if vault exists by ID
     */
    bool hasVault(const std::string& id) const;

    /**
     * @brief Get number of vaults
     */
    size_t getVaultCount() const;

private:
    /**
     * @brief Load vaults from config file
     */
    void loadConfig();

    /**
     * @brief Save vaults to config file
     */
    void saveConfig();

    /**
     * @brief Generate unique ID (UUID v4)
     */
    std::string generateId() const;

    /**
     * @brief Get current timestamp in ISO 8601 format
     */
    std::string getCurrentTimestamp() const;

    /**
     * @brief Get default config path
     */
    static std::filesystem::path getDefaultConfigPath();

    /**
     * @brief Validate vault path
     */
    bool isValidVaultPath(const std::filesystem::path& path) const;

    std::filesystem::path configPath_;
    std::vector<Vault> vaults_;
};

// JSON serialization helpers
void to_json(nlohmann::json& j, const Vault& v);
void from_json(const nlohmann::json& j, Vault& v);

} // namespace studycenter
