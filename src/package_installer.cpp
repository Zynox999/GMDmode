#include "geode/package_installer.hpp"

#include "geode/archive_reader.hpp"
#include "geode/logger.hpp"
#include "geode/package_integrity.hpp"

#include <atomic>
#include <chrono>
#include <fstream>
#include <algorithm>
#include <system_error>
#include <utility>

namespace geode {
namespace {

std::atomic<unsigned long long> sequence{0};

std::filesystem::path unique_path(const std::filesystem::path& parent,
                                  const char* prefix,
                                  const char* suffix) {
    const auto tick = static_cast<unsigned long long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto serial = sequence.fetch_add(1, std::memory_order_relaxed);
    return parent / (std::string(prefix) + std::to_string(tick) + "." +
                     std::to_string(serial) + suffix);
}

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

bool read_manifest_identity(const std::filesystem::path& manifest,
                            std::string& id,
                            std::string& version) {
    std::error_code fs_error;
    const auto status = std::filesystem::symlink_status(manifest, fs_error);
    if (fs_error || !std::filesystem::is_regular_file(status) ||
        std::filesystem::is_symlink(status)) return false;

    std::ifstream input(manifest);
    if (!input) return false;
    std::string line;
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        const auto separator = line.find('=');
        if (separator == std::string::npos) continue;
        const auto key = trim(line.substr(0, separator));
        const auto value = trim(line.substr(separator + 1));
        if (key == "id") id = value;
        else if (key == "version") version = value;
    }
    return !input.bad() && !id.empty() && !version.empty();
}

bool valid_catalog_package(const CatalogEntry& entry) {
    return !entry.id.empty() && !entry.version.empty() &&
           is_allowed_package_url(entry.package_url) &&
           entry.sha256.size() == 64;
}

} // namespace

bool install_catalog_package_from_archive(
    const CatalogEntry& catalog_entry,
    const std::filesystem::path& archive,
    const ModManager& manager,
    const std::filesystem::path& staging_parent,
    std::string& error,
    const std::function<void(const std::string&)>& progress,
    const std::atomic_bool* cancel) {
    error.clear();
    if (cancel && cancel->load(std::memory_order_relaxed)) {
        error = "Installation cancelled.";
        return false;
    }
    std::error_code fs_error;
    const auto parent_status = std::filesystem::symlink_status(staging_parent, fs_error);
    if (fs_error || !std::filesystem::is_directory(parent_status) ||
        std::filesystem::is_symlink(parent_status)) {
        error = "Package staging parent must be an existing normal directory.";
        return false;
    }
    const auto archive_status = std::filesystem::symlink_status(archive, fs_error);
    if (fs_error || !std::filesystem::is_regular_file(archive_status) ||
        std::filesystem::is_symlink(archive_status)) {
        error = "Package archive must be an existing regular file.";
        return false;
    }

    if (cancel && cancel->load(std::memory_order_relaxed)) { error = "Installation cancelled."; return false; }
    if (progress) progress("Validating archive...");
    std::vector<ZipArchiveEntry> entries;
    if (!read_zip_directory(archive, entries, error)) return false;

    if (cancel && cancel->load(std::memory_order_relaxed)) { error = "Installation cancelled."; return false; }
    if (progress) progress("Extracting package...");
    const auto staging = unique_path(staging_parent, ".gmdmode-stage-", "");
    if (!extract_zip_to_staging(archive, staging, entries, error)) return false;

    const auto cleanup = [&]() {
        std::error_code ignored;
        std::filesystem::remove_all(staging, ignored);
    };

    std::string package_id;
    std::string package_version;
    if (!read_manifest_identity(staging / "mod.ini", package_id, package_version)) {
        error = "Package must contain a valid root-level mod.ini.";
        cleanup();
        return false;
    }
    if (package_id != catalog_entry.id || package_version != catalog_entry.version) {
        error = "Package mod.ini ID or version does not match the catalog entry.";
        cleanup();
        return false;
    }

    if (cancel && cancel->load(std::memory_order_relaxed)) {
        error = "Installation cancelled.";
        cleanup();
        return false;
    }
    if (progress) progress("Installing mod...");
    if (!manager.install_from_directory(staging)) {
        error = "The extracted package failed mod installation validation.";
        cleanup();
        return false;
    }

    cleanup();
    Logger::write(LogLevel::info, "Installed catalog package: " + catalog_entry.id);
    return true;
}

bool install_catalog_package(
    const CatalogEntry& catalog_entry,
    const ModManager& manager,
    const std::filesystem::path& staging_parent,
    std::string& error,
    const std::function<void(const std::string&)>& progress,
    const std::atomic_bool* cancel) {
    error.clear();
    if (cancel && cancel->load(std::memory_order_relaxed)) { error = "Installation cancelled."; return false; }
    if (!valid_catalog_package(catalog_entry)) {
        error = "Catalog package URL or SHA-256 metadata is invalid.";
        return false;
    }
    std::error_code fs_error;
    const auto parent_status = std::filesystem::symlink_status(staging_parent, fs_error);
    if (fs_error || !std::filesystem::is_directory(parent_status) ||
        std::filesystem::is_symlink(parent_status)) {
        error = "Package staging parent must be an existing normal directory.";
        return false;
    }

    const auto archive = unique_path(staging_parent, ".gmdmode-download-", ".zip");
    if (progress) progress("Downloading package and checking SHA-256...");
    const auto download_progress = [&](std::uint64_t received, std::uint64_t total) {
        if (!progress) return;
        std::string status = "Downloading package: " + std::to_string(received) + " bytes";
        if (total > 0) {
            const auto percent = std::min<std::uint64_t>(100, (received * 100) / total);
            status = "Downloading package: " + std::to_string(percent) + "% (" +
                std::to_string(received) + " / " + std::to_string(total) + " bytes)";
        }
        progress(status);
    };
    if (!download_verified_package_https(catalog_entry.package_url,
                                         catalog_entry.sha256, archive,
                                         100ULL * 1024ULL * 1024ULL,
                                         download_progress, cancel)) {
        error = (cancel && cancel->load(std::memory_order_relaxed))
            ? "Installation cancelled." : "Package download or SHA-256 verification failed.";
        std::filesystem::remove(archive, fs_error);
        return false;
    }

    const bool installed = install_catalog_package_from_archive(
        catalog_entry, archive, manager, staging_parent, error, progress, cancel);
    std::filesystem::remove(archive, fs_error);
    return installed;
}

} // namespace geode
