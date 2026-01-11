#include "formula_collection_generator.h"
#include "markdown_parser.h"
#include <fstream>
#include <iostream>
#include <sstream>

namespace studycenter {

std::filesystem::path FormulaCollectionGenerator::generate(
    const std::filesystem::path& vaultPath,
    const std::string& category
) {
    if (!isValidVaultPath(vaultPath)) {
        throw std::runtime_error("Invalid vault path: " + vaultPath.string());
    }

    std::cout << "[FormulaGenerator] Generating formula collection for category: "
              << category << std::endl;

    // Collect all formulas for this category
    auto formulas = collectFormulas(vaultPath, category);

    // Deduplicate
    formulas = deduplicateFormulas(formulas);

    std::cout << "[FormulaGenerator] Found " << formulas.size()
              << " unique formulas for " << category << std::endl;

    // Generate output file path
    std::filesystem::path outputPath = vaultPath / ("Formelsammlung_" + category + ".md");

    // Write collection file
    writeCollection(outputPath, category, formulas);

    std::cout << "[FormulaGenerator] Generated: " << outputPath << std::endl;

    return outputPath;
}

std::map<std::string, std::filesystem::path> FormulaCollectionGenerator::generateAll(
    const std::filesystem::path& vaultPath
) {
    if (!isValidVaultPath(vaultPath)) {
        throw std::runtime_error("Invalid vault path: " + vaultPath.string());
    }

    std::cout << "[FormulaGenerator] Scanning vault for all categories..." << std::endl;

    // Scan vault for all files
    FileScanner scanner;
    auto files = scanner.scanVault(vaultPath);

    // Collect all formulas from all files
    MarkdownParser parser;
    ContentBlockExtractor extractor;

    std::map<std::string, std::vector<ContentBlock>> formulasByCategory;

    for (const auto& file : files) {
        try {
            auto doc = parser.parse(vaultPath / file.path);
            auto blocks = extractor.extract(doc, file.path.string());

            // Filter for formulas only
            for (const auto& block : blocks) {
                if (block.type == BlockType::FORMULA) {
                    formulasByCategory[block.category].push_back(block);
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[FormulaGenerator] Error parsing " << file.path
                      << ": " << e.what() << std::endl;
        }
    }

    // Generate collection for each category
    std::map<std::string, std::filesystem::path> results;

    for (const auto& [category, formulas] : formulasByCategory) {
        try {
            auto outputPath = generate(vaultPath, category);
            results[category] = outputPath;
        } catch (const std::exception& e) {
            std::cerr << "[FormulaGenerator] Error generating for " << category
                      << ": " << e.what() << std::endl;
        }
    }

    return results;
}

std::vector<ContentBlock> FormulaCollectionGenerator::collectFormulas(
    const std::filesystem::path& vaultPath,
    const std::string& category
) {
    std::vector<ContentBlock> formulas;

    // Scan all files in vault
    FileScanner scanner;
    auto files = scanner.scanVault(vaultPath);

    // Parse each file and extract formulas
    MarkdownParser parser;
    ContentBlockExtractor extractor;

    for (const auto& file : files) {
        try {
            auto doc = parser.parse(vaultPath / file.path);
            auto blocks = extractor.extract(doc, file.path.string());

            // Filter for formulas in this category
            for (const auto& block : blocks) {
                if (block.type == BlockType::FORMULA && block.category == category) {
                    formulas.push_back(block);
                }
            }
        } catch (const std::exception& e) {
            std::cerr << "[FormulaGenerator] Error parsing " << file.path
                      << ": " << e.what() << std::endl;
        }
    }

    return formulas;
}

void FormulaCollectionGenerator::writeCollection(
    const std::filesystem::path& outputPath,
    const std::string& category,
    const std::vector<ContentBlock>& formulas
) {
    std::ofstream file(outputPath);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to create file: " + outputPath.string());
    }

    // Write header
    file << "# Formelsammlung " << category << "\n\n";
    file << "Auto-generiert aus allen Notizen mit `#Formel=" << category << "`\n\n";
    file << "---\n\n";

    // Write each formula
    int count = 1;
    for (const auto& formula : formulas) {
        file << "## Formel " << count++ << "\n\n";
        file << formula.content << "\n\n";

        // Add source link
        std::string sourceLink = createObsidianLink(
            std::filesystem::path(formula.sourceFile),
            outputPath.parent_path()
        );

        file << "*Quelle: " << sourceLink << "*\n\n";
        file << "---\n\n";
    }

    file.close();
}

std::string FormulaCollectionGenerator::createObsidianLink(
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

std::vector<ContentBlock> FormulaCollectionGenerator::deduplicateFormulas(
    const std::vector<ContentBlock>& formulas
) {
    std::vector<ContentBlock> unique;
    std::set<std::string> seen;

    for (const auto& formula : formulas) {
        // Use content as deduplication key
        if (seen.find(formula.content) == seen.end()) {
            unique.push_back(formula);
            seen.insert(formula.content);
        }
    }

    if (unique.size() < formulas.size()) {
        std::cout << "[FormulaGenerator] Removed "
                  << (formulas.size() - unique.size())
                  << " duplicate formulas" << std::endl;
    }

    return unique;
}

bool FormulaCollectionGenerator::isValidVaultPath(const std::filesystem::path& path) {
    return std::filesystem::exists(path) && std::filesystem::is_directory(path);
}

} // namespace studycenter
