#include "summary_generator.h"
#include "markdown_parser.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <regex>

namespace studycenter {

std::filesystem::path SummaryGenerator::generate(
    const std::filesystem::path& vaultPath,
    const std::string& category
) {
    if (!isValidVaultPath(vaultPath)) {
        throw std::runtime_error("Invalid vault path: " + vaultPath.string());
    }

    std::cout << "[SummaryGenerator] Generating summary collection for category: "
              << category << std::endl;

    // Collect all summaries for this category
    auto summaries = collectSummaries(vaultPath, category);

    // Deduplicate
    summaries = deduplicateSummaries(summaries);

    // Sort chronologically (newest first)
    summaries = sortSummariesByDate(summaries, vaultPath);

    std::cout << "[SummaryGenerator] Found " << summaries.size()
              << " unique summaries for " << category << std::endl;

    // Generate output file path
    std::filesystem::path outputPath = vaultPath / ("Zusammenfassung_" + category + ".md");

    // Write collection file
    writeCollection(outputPath, category, summaries);

    std::cout << "[SummaryGenerator] Generated: " << outputPath << std::endl;

    return outputPath;
}

std::map<std::string, std::filesystem::path> SummaryGenerator::generateAll(
    const std::filesystem::path& vaultPath
) {
    if (!isValidVaultPath(vaultPath)) {
        throw std::runtime_error("Invalid vault path: " + vaultPath.string());
    }

    std::cout << "[SummaryGenerator] Scanning vault for all categories..." << std::endl;

    // Scan vault for all files
    FileScanner scanner;
    auto files = scanner.scanVault(vaultPath);

    // Collect all summaries from all files
    MarkdownParser parser;
    ContentBlockExtractor extractor;

    std::map<std::string, std::vector<ContentBlock>> summariesByCategory;

    for (const auto& file : files) {
        try {
            auto doc = parser.parse(vaultPath / file.path);
            auto blocks = extractor.extract(doc, file.path.string());

            // Filter for summaries only
            for (const auto& block : blocks) {
                if (block.type == BlockType::SUMMARY) {
                    summariesByCategory[block.category].push_back(block);
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[SummaryGenerator] Error parsing " << file.path
                      << ": " << e.what() << std::endl;
        }
    }

    // Generate collection for each category
    std::map<std::string, std::filesystem::path> results;

    for (const auto& [category, summaries] : summariesByCategory) {
        try {
            auto outputPath = generate(vaultPath, category);
            results[category] = outputPath;
        } catch (const std::exception& e) {
            std::cerr << "[SummaryGenerator] Error generating for " << category
                      << ": " << e.what() << std::endl;
        }
    }

    return results;
}

std::vector<ContentBlock> SummaryGenerator::collectSummaries(
    const std::filesystem::path& vaultPath,
    const std::string& category
) {
    std::vector<ContentBlock> summaries;

    // Scan all files in vault
    FileScanner scanner;
    auto files = scanner.scanVault(vaultPath);

    // Parse each file and extract summaries
    MarkdownParser parser;
    ContentBlockExtractor extractor;

    for (const auto& file : files) {
        try {
            auto doc = parser.parse(vaultPath / file.path);
            auto blocks = extractor.extract(doc, file.path.string());

            // Filter for summaries in this category
            for (const auto& block : blocks) {
                if (block.type == BlockType::SUMMARY && block.category == category) {
                    summaries.push_back(block);
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[SummaryGenerator] Error parsing " << file.path
                      << ": " << e.what() << std::endl;
        }
    }

    return summaries;
}

void SummaryGenerator::writeCollection(
    const std::filesystem::path& outputPath,
    const std::string& category,
    const std::vector<ContentBlock>& summaries
) {
    std::ofstream file(outputPath);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to create file: " + outputPath.string());
    }

    // Write header
    file << "# Zusammenfassung " << category << "\n\n";
    file << "Auto-generiert aus allen Notizen mit `#Zusammenfassung=" << category << "`\n\n";
    file << "Sortiert: Neueste zuerst\n\n";
    file << "---\n\n";

    // Write each summary
    for (const auto& summary : summaries) {
        // Extract date for header
        std::string date = extractDate(summary, outputPath.parent_path());

        file << "## " << date << "\n\n";
        file << summary.content << "\n\n";

        // Add source link
        std::string sourceLink = createObsidianLink(
            std::filesystem::path(summary.sourceFile),
            outputPath.parent_path()
        );

        file << "*Quelle: " << sourceLink << "*\n\n";
        file << "---\n\n";
    }

    file.close();
}

std::string SummaryGenerator::createObsidianLink(
    const std::filesystem::path& filePath,
    const std::filesystem::path& vaultPath
) {
    // Get relative path from vault
    std::filesystem::path relativePath;

    try {
        relativePath = std::filesystem::relative(filePath, vaultPath);
    } catch (const std::exception&) {
        // If relative fails, use filename only
        relativePath = filePath.filename();
    }

    // Remove .md extension
    std::string linkPath = relativePath.string();
    if (linkPath.length() >= 3 && linkPath.substr(linkPath.length() - 3) == ".md") {
        linkPath = linkPath.substr(0, linkPath.length() - 3);
    }

    // Replace path separators with /
    std::replace(linkPath.begin(), linkPath.end(), '\\', '/');

    return "[[" + linkPath + "]]";
}

std::vector<ContentBlock> SummaryGenerator::deduplicateSummaries(
    const std::vector<ContentBlock>& summaries
) {
    std::vector<ContentBlock> unique;
    std::set<std::string> seen;

    for (const auto& summary : summaries) {
        // Use content as deduplication key
        if (seen.find(summary.content) == seen.end()) {
            unique.push_back(summary);
            seen.insert(summary.content);
        }
    }

    if (unique.size() < summaries.size()) {
        std::cout << "[SummaryGenerator] Removed "
                  << (summaries.size() - unique.size())
                  << " duplicate summaries" << std::endl;
    }

    return unique;
}

std::vector<ContentBlock> SummaryGenerator::sortSummariesByDate(
    const std::vector<ContentBlock>& summaries,
    const std::filesystem::path& vaultPath
) {
    std::vector<ContentBlock> sorted = summaries;

    // Sort by extracted date (newest first)
    std::sort(sorted.begin(), sorted.end(), [this, &vaultPath](const ContentBlock& a, const ContentBlock& b) {
        std::string dateA = extractDate(a, vaultPath);
        std::string dateB = extractDate(b, vaultPath);
        return dateA > dateB; // Descending order (newest first)
    });

    return sorted;
}

bool SummaryGenerator::isValidVaultPath(const std::filesystem::path& path) {
    return std::filesystem::exists(path) && std::filesystem::is_directory(path);
}

std::string SummaryGenerator::extractDate(
    const ContentBlock& summary,
    const std::filesystem::path& vaultPath
) {
    // Try to find date in content (format: YYYY-MM-DD)
    std::regex dateRegex(R"((\d{4}-\d{2}-\d{2}))");
    std::smatch match;

    if (std::regex_search(summary.content, match, dateRegex)) {
        return match[1].str();
    }

    // Fallback: use file modification date
    try {
        std::filesystem::path filePath = vaultPath / summary.sourceFile;
        if (std::filesystem::exists(filePath)) {
            auto ftime = std::filesystem::last_write_time(filePath);
            auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
                ftime - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now()
            );
            auto tt = std::chrono::system_clock::to_time_t(sctp);
            std::tm tm = *std::localtime(&tt);

            std::ostringstream oss;
            oss << std::put_time(&tm, "%Y-%m-%d");
            return oss.str();
        }
    } catch (const std::exception& e) {
        std::cerr << "[SummaryGenerator] Error getting file date: " << e.what() << std::endl;
    }

    // Default fallback
    return "Undated";
}

} // namespace studycenter
