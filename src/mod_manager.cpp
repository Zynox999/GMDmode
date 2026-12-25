#include "geode/mod_manager.hpp"

#include "geode/logger.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace geode {
namespace {

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

bool parse_bool(const std::string& value) {
    return value == "true" || value == "1" || value == "yes";
}

bool is_valid_id(const std::string& id) {
    if (id.empty() || id.front() == '.' || id.back() == '.' ||
        id.find('.') == std::string::npos) {
        return false;
    }

    bool previous_was_dot = false;
    for (const unsigned char character : id) {
        const bool allowed =
            (character >= 'a' && character <= 'z') ||
            (character >= 'A' && character <= 'Z') ||
            (character >= '0' && character <= '9') ||
            character == '_' || character == '-' || character == '.';
        if (!allowed) return false;
        if (character == '.' && previous_was_dot) return false;
        previous_was_dot = character == '.';
    }
    return true;
}

bool is_valid_version(const std::string& version) {
    if (version.empty()) return false;

    std::size_t component_count = 1;
    bool component_has_digit = false;
    for (const unsigned char character : version) {
        if (character >= '0' && character <= '9') {
            component_has_digit = true;
        } else if (character == '.') {
            if (!component_has_digit) return false;
            ++component_count;
            component_has_digit = false;
        } else {
            return false;
        }
    }

    return component_has_digit && component_count >= 2;
}

// Write to a sibling temporary file first, then replace the manifest in one step.
bool replace_file_atomically(const std::filesystem::path& destination,
                             const std::vector<std::string>& lines) {
    auto temporary = destination;
    temporary += ".tmp";

    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            Logger::write(LogLevel::error, "Could not create temporary mod metadata file.");
            return false;
        }

        for (const auto& line : lines) {
            output << line << '\n';
        }
        output.flush();
        if (!output) {
            output.close();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            Logger::write(LogLevel::error, "Could not write temporary mod metadata file.");
            return false;
        }
    }

#ifdef _WIN32
    const bool replaced = MoveFileExW(
        temporary.c_str(), destination.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    const bool replaced = std::rename(temporary.c_str(), destination.c_str()) == 0;
#endif

    if (!replaced) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        Logger::write(LogLevel::error, "Could not replace mod metadata file.");
    }
    return replaced;
}

} // namespace

ModManager::ModManager(std::filesystem::path mods_directory)
    : mods_directory_(std::move(mods_directory)) {}

std::vector<ModInfo> ModManager::discover() const {
    std::vector<ModInfo> mods;
    std::unordered_set<std::string> discovered_ids;
    std::error_code error;

    if (!std::filesystem::exists(mods_directory_, error)) {
        Logger::write(LogLevel::warning, "Mods directory does not exist yet.");
        return mods;
    }
    if (error || !std::filesystem::is_directory(mods_directory_, error)) {
        Logger::write(LogLevel::error, "Mods path is not a readable directory.");
        return mods;
    }

    std::filesystem::directory_iterator iterator(mods_directory_, error);
    const std::filesystem::directory_iterator end;
    if (error) {
        Logger::write(LogLevel::error, "Could not open the mods directory.");
        return mods;
    }

    for (; iterator != end; iterator.increment(error)) {
        if (error) {
            Logger::write(LogLevel::error, "Could not continue reading the mods directory.");
            break;
        }

        const auto& entry = *iterator;
        std::error_code entry_error;
        const auto directory_status = entry.symlink_status(entry_error);
        if (entry_error || std::filesystem::is_symlink(directory_status) ||
            !std::filesystem::is_directory(directory_status)) continue;

        const auto manifest = entry.path() / "mod.ini";
        const auto manifest_status = std::filesystem::symlink_status(manifest, entry_error);
        if (entry_error || std::filesystem::is_symlink(manifest_status) ||
            !std::filesystem::is_regular_file(manifest_status)) continue;

        std::ifstream input(manifest);
        if (!input) {
            Logger::write(LogLevel::warning, "Could not open a mod.ini file.");
            continue;
        }

        ModInfo info;
        info.directory = entry.path().string();
        std::string line;
        while (std::getline(input, line)) {
            line = trim(line);
            if (line.empty() || line.front() == '#' || line.front() == ';') continue;

            const auto separator = line.find('=');
            if (separator == std::string::npos) continue;

            const auto key = trim(line.substr(0, separator));
            const auto value = trim(line.substr(separator + 1));
            if (key == "id") info.id = value;
            else if (key == "name") info.name = value;
            else if (key == "version") info.version = value;
            else if (key == "description") info.description = value;
            else if (key == "enabled") info.enabled = parse_bool(value);
        }

        if (input.bad()) {
            Logger::write(LogLevel::warning, "Could not finish reading a mod.ini file.");
            continue;
        }

        if (!is_valid_id(info.id)) {
            Logger::write(LogLevel::warning,
                          "Skipped a mod with an invalid ID: " + entry.path().filename().string());
            continue;
        }
        if (info.name.empty() || !is_valid_version(info.version)) {
            Logger::write(LogLevel::warning,
                          "Skipped a mod with invalid or incomplete metadata: " +
                          entry.path().filename().string());
            continue;
        }
        if (!discovered_ids.insert(info.id).second) {
            Logger::write(LogLevel::warning, "Skipped a mod with a duplicate ID: " + info.id);
            continue;
        }

        mods.push_back(std::move(info));
    }

    // Keep the installed-mod list stable regardless of filesystem enumeration order.
    std::sort(mods.begin(), mods.end(), [](const ModInfo& left, const ModInfo& right) {
        const auto left_name = left.name;
        const auto right_name = right.name;
        const auto compare_case_insensitive = [](const std::string& a, const std::string& b) {
            return std::lexicographical_compare(
                a.begin(), a.end(), b.begin(), b.end(),
                [](unsigned char x, unsigned char y) {
                    return std::tolower(x) < std::tolower(y);
                });
        };
        if (compare_case_insensitive(left_name, right_name)) return true;
        if (compare_case_insensitive(right_name, left_name)) return false;
        return left.id < right.id;
    });

    return mods;
}

bool ModManager::set_enabled(const std::string& id, bool enabled) const {
    if (!is_valid_id(id)) {
        Logger::write(LogLevel::warning, "Refusing to update a mod with an invalid ID.");
        return false;
    }

    const auto mods = discover();
    for (const auto& mod : mods) {
        if (mod.id != id) continue;

        const auto manifest = std::filesystem::path(mod.directory) / "mod.ini";
        std::ifstream input(manifest);
        if (!input) {
            Logger::write(LogLevel::error, "Could not read mod metadata before updating it.");
            return false;
        }

        std::vector<std::string> lines;
        std::string line;
        bool found_enabled = false;
        while (std::getline(input, line)) {
            const auto clean = trim(line);
            const auto separator = clean.find('=');
            if (separator != std::string::npos &&
                trim(clean.substr(0, separator)) == "enabled") {
                line = std::string("enabled=") + (enabled ? "true" : "false");
                found_enabled = true;
            }
            lines.push_back(line);
        }

        if (input.bad()) {
            Logger::write(LogLevel::error, "Could not finish reading mod metadata.");
            return false;
        }
        input.close();

        if (!found_enabled) {
            lines.push_back(std::string("enabled=") + (enabled ? "true" : "false"));
        }

        return replace_file_atomically(manifest, lines);
    }

    return false;
}


bool ModManager::install_from_directory(const std::filesystem::path& source) const {
    std::error_code error;
    const auto source_status = std::filesystem::symlink_status(source, error);
    if (error || !std::filesystem::is_directory(source_status) ||
        std::filesystem::is_symlink(source_status)) {
        Logger::write(LogLevel::warning, "Install rejected: source is not a normal directory: " + source.string() + (error ? " (" + error.message() + ")" : ""));
        return false;
    }

    const auto manifest = source / "mod.ini";
    const auto manifest_status = std::filesystem::symlink_status(manifest, error);
    if (error || !std::filesystem::is_regular_file(manifest_status) ||
        std::filesystem::is_symlink(manifest_status)) {
        Logger::write(LogLevel::warning, "Install rejected: source does not contain a regular mod.ini: " + manifest.string() + (error ? " (" + error.message() + ")" : ""));
        return false;
    }

    std::ifstream input(manifest);
    if (!input) {
        Logger::write(LogLevel::error, "Install failed: could not read mod.ini: " + manifest.string());
        return false;
    }

    std::string id;
    std::string name;
    std::string version;
    std::string line;
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        const auto separator = line.find('=');
        if (separator == std::string::npos) continue;
        const auto key = trim(line.substr(0, separator));
        const auto value = trim(line.substr(separator + 1));
        if (key == "id") id = value;
        else if (key == "name") name = value;
        else if (key == "version") version = value;
    }
    if (input.bad() || !is_valid_id(id) || name.empty() || !is_valid_version(version)) {
        Logger::write(LogLevel::warning, "Install rejected: mod metadata is invalid or incomplete in " + manifest.string() + " (expected a valid id, non-empty name, and numeric version such as 1.0).");
        return false;
    }

    const auto target = mods_directory_ / id;
    const auto source_absolute = std::filesystem::weakly_canonical(source, error);
    if (error) { Logger::write(LogLevel::error, "Install failed: could not resolve source path " + source.string() + " (" + error.message() + ")."); return false; }
    const auto mods_absolute = std::filesystem::weakly_canonical(mods_directory_, error);
    if (error && error != std::errc::no_such_file_or_directory) { Logger::write(LogLevel::error, "Install failed: could not resolve mods directory " + mods_directory_.string() + " (" + error.message() + ")."); return false; }
    error.clear();

    // Do not install from inside the managed mods directory.
    const auto relative_source = std::filesystem::relative(source_absolute, mods_absolute, error);
    if (!error && !relative_source.empty() && *relative_source.begin() != "..") {
        Logger::write(LogLevel::warning, "Install rejected: source is inside the managed mods directory.");
        return false;
    }
    error.clear();

    if (std::filesystem::exists(target, error) || error) {
        Logger::write(LogLevel::warning, "Install rejected: a mod with this ID is already installed.");
        return false;
    }
    std::filesystem::create_directories(mods_directory_, error);
    if (error) {
        Logger::write(LogLevel::error, "Install failed: could not create mods directory " + mods_directory_.string() + " (" + error.message() + ").");
        return false;
    }
    if (!std::filesystem::create_directory(target, error) || error) {
        Logger::write(LogLevel::error, "Install failed: could not create destination folder " + target.string() + (error ? " (" + error.message() + ")" : ""));
        return false;
    }

    bool copied = true;
    std::filesystem::recursive_directory_iterator iterator(
        source, std::filesystem::directory_options::none, error);
    const std::filesystem::recursive_directory_iterator end;
    if (error) copied = false;

    for (; copied && iterator != end; iterator.increment(error)) {
        if (error) {
            copied = false;
            break;
        }

        const auto entry_status = iterator->symlink_status(error);
        if (error || std::filesystem::is_symlink(entry_status) ||
            (!std::filesystem::is_directory(entry_status) &&
             !std::filesystem::is_regular_file(entry_status))) {
            copied = false;
            break;
        }

        const auto relative = std::filesystem::relative(iterator->path(), source, error);
        if (error) {
            copied = false;
            break;
        }
        const auto destination = target / relative;
        if (std::filesystem::is_directory(entry_status)) {
            std::filesystem::create_directories(destination, error);
        } else {
            std::filesystem::create_directories(destination.parent_path(), error);
            if (!error) {
                std::filesystem::copy_file(iterator->path(), destination,
                    std::filesystem::copy_options::none, error);
            }
        }
        if (error) copied = false;
    }
    if (error) copied = false;

    if (!copied) {
        std::error_code cleanup_error;
        std::filesystem::remove_all(target, cleanup_error);
        Logger::write(LogLevel::error, "Install failed while copying files from " + source.string() + " to " + target.string() + (error ? " (" + error.message() + ")" : "") + "; partial installation was removed.");
        return false;
    }

    // New installs must never execute automatically, even if the package
    // requested enabled=true in its manifest.
    if (!set_enabled(id, false)) {
        std::error_code cleanup_error;
        std::filesystem::remove_all(target, cleanup_error);
        Logger::write(LogLevel::error, "Install failed: could not force the new mod into the disabled state.");
        return false;
    }

    Logger::write(LogLevel::info, "Installed mod: " + id);
    return true;
}

bool ModManager::remove_mod(const std::string& id) const {
    if (!is_valid_id(id)) {
        Logger::write(LogLevel::warning, "Removal rejected: invalid mod ID.");
        return false;
    }

    const auto mods = discover();
    for (const auto& mod : mods) {
        if (mod.id != id) continue;

        std::error_code error;
        const auto directory = std::filesystem::path(mod.directory);
        const auto status = std::filesystem::symlink_status(directory, error);
        if (error || !std::filesystem::is_directory(status) ||
            std::filesystem::is_symlink(status)) {
            Logger::write(LogLevel::error, "Removal rejected: mod folder is not a normal directory.");
            return false;
        }

        const auto root = std::filesystem::weakly_canonical(mods_directory_, error);
        if (error) return false;
        const auto canonical_directory = std::filesystem::weakly_canonical(directory, error);
        if (error || canonical_directory.parent_path() != root) {
            Logger::write(LogLevel::error, "Removal rejected: mod folder is outside the managed mods directory.");
            return false;
        }

        std::filesystem::remove_all(canonical_directory, error);
        if (error) {
            Logger::write(LogLevel::error, "Could not remove mod directory: " + id);
            return false;
        }
        Logger::write(LogLevel::info, "Removed mod: " + id);
        return true;
    }

    Logger::write(LogLevel::warning, "Removal failed: mod was not found: " + id);
    return false;
}

} // namespace geode
