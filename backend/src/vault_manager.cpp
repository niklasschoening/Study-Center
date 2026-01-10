#include "vault_manager.h"
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <iomanip>
#include <chrono>

namespace studycenter {

// JSON serialization
void to_json(nlohmann::json& j, const Vault& v) {
    j = nlohmann::json{
        {"id", v.id},
        {"name", v.name},
        {"path", v.path.string()},
        {"created", v.created}
    };
}

void from_json(const nlohmann::json& j, Vault& v) {
    j.at("id").get_to(v.id);
    j.at("name").get_to(v.name);
    v.path = j.at("path").get<std::string>();
    j.at("created").get_to(v.created);
}

VaultManager::VaultManager(const std::filesystem::path& configPath)
    : configPath_(configPath)
{
    // Ensure config directory exists
    auto configDir = configPath_.parent_path();
    if (!std::filesystem::exists(configDir)) {
        std::filesystem::create_directories(configDir);
        std::cout << "[VaultManager] Created config directory: " << configDir << std::endl;
    }

    // Load existing config
    loadConfig();
}

Vault VaultManager::addVault(const std::string& name, const std::filesystem::path& path) {
    // Validate path
    if (!isValidVaultPath(path)) {
        throw std::invalid_argument("Invalid vault path: " + path.string());
    }

    // Check if vault already exists (by path)
    for (const auto& vault : vaults_) {
        if (std::filesystem::equivalent(vault.path, path)) {
            throw std::runtime_error("Vault already exists at path: " + path.string());
        }
    }

    // Create new vault
    Vault vault;
    vault.id = generateId();
    vault.name = name;
    vault.path = std::filesystem::absolute(path);
    vault.created = getCurrentTimestamp();

    // Add to list
    vaults_.push_back(vault);

    // Save config
    saveConfig();

    std::cout << "[VaultManager] Added vault: " << name << " (" << vault.id << ")" << std::endl;

    return vault;
}

std::vector<Vault> VaultManager::listVaults() const {
    return vaults_;
}

bool VaultManager::removeVault(const std::string& id) {
    auto it = std::find_if(vaults_.begin(), vaults_.end(),
        [&id](const Vault& v) { return v.id == id; });

    if (it == vaults_.end()) {
        return false;
    }

    std::cout << "[VaultManager] Removing vault: " << it->name << " (" << id << ")" << std::endl;

    vaults_.erase(it);
    saveConfig();

    return true;
}

Vault VaultManager::getVault(const std::string& id) const {
    auto it = std::find_if(vaults_.begin(), vaults_.end(),
        [&id](const Vault& v) { return v.id == id; });

    if (it == vaults_.end()) {
        throw std::runtime_error("Vault not found: " + id);
    }

    return *it;
}

bool VaultManager::hasVault(const std::string& id) const {
    return std::find_if(vaults_.begin(), vaults_.end(),
        [&id](const Vault& v) { return v.id == id; }) != vaults_.end();
}

size_t VaultManager::getVaultCount() const {
    return vaults_.size();
}

void VaultManager::loadConfig() {
    // If config file doesn't exist, start with empty vault list
    if (!std::filesystem::exists(configPath_)) {
        std::cout << "[VaultManager] No config file found, starting fresh" << std::endl;
        vaults_.clear();
        return;
    }

    try {
        std::ifstream file(configPath_);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open config file: " + configPath_.string());
        }

        nlohmann::json config;
        file >> config;

        if (config.contains("vaults") && config["vaults"].is_array()) {
            vaults_ = config["vaults"].get<std::vector<Vault>>();
            std::cout << "[VaultManager] Loaded " << vaults_.size() << " vaults from config" << std::endl;
        }

    } catch (const std::exception& e) {
        std::cerr << "[VaultManager] Error loading config: " << e.what() << std::endl;
        vaults_.clear();
    }
}

void VaultManager::saveConfig() {
    try {
        nlohmann::json config;
        config["vaults"] = vaults_;

        std::ofstream file(configPath_);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open config file for writing: " + configPath_.string());
        }

        file << config.dump(2); // Pretty print with 2 spaces
        file.close();

        std::cout << "[VaultManager] Saved config to: " << configPath_ << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "[VaultManager] Error saving config: " << e.what() << std::endl;
    }
}

std::string VaultManager::generateId() const {
    // Simple UUID v4 generation
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 15);

    const char* hex = "0123456789abcdef";
    std::stringstream ss;

    // Format: xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx
    for (int i = 0; i < 36; ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            ss << '-';
        } else if (i == 14) {
            ss << '4'; // Version 4
        } else if (i == 19) {
            ss << hex[(dis(gen) & 0x3) | 0x8]; // Variant bits
        } else {
            ss << hex[dis(gen)];
        }
    }

    return ss.str();
}

std::string VaultManager::getCurrentTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto tt = std::chrono::system_clock::to_time_t(now);

    std::ostringstream oss;
    oss << std::put_time(std::gmtime(&tt), "%Y-%m-%dT%H:%M:%SZ");

    return oss.str();
}

std::filesystem::path VaultManager::getDefaultConfigPath() {
    // Get user home directory
    const char* home = nullptr;

#ifdef _WIN32
    home = std::getenv("APPDATA");
    if (!home) {
        home = std::getenv("USERPROFILE");
    }
#else
    home = std::getenv("HOME");
#endif

    if (!home) {
        throw std::runtime_error("Could not determine home directory");
    }

    std::filesystem::path configDir(home);

#ifdef _WIN32
    configDir /= "StudyCenter";
#elif __APPLE__
    configDir /= "Library/Application Support/StudyCenter";
#else
    configDir /= ".studycenter";
#endif

    return configDir / "vaults.json";
}

bool VaultManager::isValidVaultPath(const std::filesystem::path& path) const {
    // Check if path exists
    if (!std::filesystem::exists(path)) {
        return false;
    }

    // Check if it's a directory
    if (!std::filesystem::is_directory(path)) {
        return false;
    }

    // Path is valid
    return true;
}

} // namespace studycenter
