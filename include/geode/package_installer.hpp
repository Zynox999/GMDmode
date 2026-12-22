#pragma once

#include "geode/catalog.hpp"
#include "geode/mod_manager.hpp"

#include <atomic>
#include <filesystem>
#include <functional>
#include <string>

namespace geode {

// Installs a catalog package from an already downloaded ZIP archive.
// The archive is safety-validated, extracted to a private staging directory,
// and its root mod.ini must match the catalog ID and version.
[[nodiscard]] bool install_catalog_package_from_archive(
    const CatalogEntry& catalog_entry,
    const std::filesystem::path& archive,
    const ModManager& manager,
    const std::filesystem::path& staging_parent,
    std::string& error,
    const std::function<void(const std::string&)>& progress = {},
    const std::atomic_bool* cancel = nullptr);

// Downloads a catalog package with SHA-256 verification, then installs it.
// Network download is currently supported on Windows only.
[[nodiscard]] bool install_catalog_package(
    const CatalogEntry& catalog_entry,
    const ModManager& manager,
    const std::filesystem::path& staging_parent,
    std::string& error,
    const std::function<void(const std::string&)>& progress = {},
    const std::atomic_bool* cancel = nullptr);

} // namespace geode
