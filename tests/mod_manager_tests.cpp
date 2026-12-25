#include "geode/archive_reader.hpp"
#include "geode/archive_safety.hpp"
#include "geode/catalog.hpp"
#include "geode/logger.hpp"
#include "geode/mod_manager.hpp"
#include "geode/native_mod_loader.hpp"
#include "geode/package_integrity.hpp"
#include "geode/package_installer.hpp"

#include <zlib.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

void write_file(const std::filesystem::path& path, const std::string& content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path);
    if (!output) throw std::runtime_error("Could not create test manifest.");
    output << content;
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Could not read test manifest.");
    return std::string(std::istreambuf_iterator<char>(input),
                       std::istreambuf_iterator<char>());
}



void test_sha256_file(const std::filesystem::path& root) {
    const auto file = root / "sha256-input.bin";
    write_file(file, "abc");
    std::string digest;
    require(geode::sha256_file(file, digest), "SHA-256 should hash a readable file.");
    require(digest == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
            "SHA-256 should match the standard abc test vector.");
    require(geode::verify_sha256_file(file,
                "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD"),
            "SHA-256 verification should accept uppercase expected digests.");
    require(!geode::verify_sha256_file(file,
                "0000000000000000000000000000000000000000000000000000000000000000"),
            "SHA-256 verification should reject a mismatched digest.");
    require(!geode::verify_sha256_file(file, "not-a-digest"),
            "SHA-256 verification should reject malformed digests.");
    write_file(file, "");
    require(geode::sha256_file(file, digest), "SHA-256 should hash an empty file.");
    require(digest == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
            "SHA-256 should match the standard empty-file test vector.");
    require(geode::verify_sha256_file(file,
                "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
            "SHA-256 verification should accept the empty-file test vector.");
    require(!geode::sha256_file(root / "missing.bin", digest), "Missing files must fail hashing.");
    require(digest.empty(), "Failed hashing must clear the output digest.");
    require(geode::is_allowed_package_url("https://github.com/example/mod.zip"), "GitHub HTTPS package URL should be allowed.");
    require(geode::is_allowed_package_url("https://objects.githubusercontent.com/file.zip"), "GitHub asset host should be allowed.");
    require(!geode::is_allowed_package_url("http://github.com/file.zip"), "HTTP package URLs must be rejected.");
    require(!geode::is_allowed_package_url("https://github.com.evil.test/file.zip"), "Lookalike hosts must be rejected.");
    require(!geode::is_allowed_package_url("https://user@github.com/file.zip"), "URLs with user info must be rejected.");
    require(!geode::is_allowed_package_url("https://github.com:444/file.zip"), "Nonstandard HTTPS ports must be rejected.");
}


void test_zip_directory_reader(const std::filesystem::path& root) {
    const auto archive = root / "malformed.zip";
    write_file(archive, "not a zip archive");
    std::vector<geode::ZipArchiveEntry> entries;
    std::string error;
    require(!geode::read_zip_directory(archive, entries, error),
            "A malformed ZIP file must be rejected.");
    require(entries.empty(), "Failed ZIP parsing must not expose partial entries.");
    require(!error.empty(), "ZIP parser should explain malformed input.");
    require(!geode::read_zip_directory(root / "missing.zip", entries, error),
            "A missing ZIP file must be rejected.");

    // Minimal valid single-entry stored ZIP containing mod.ini with one byte.
    std::vector<unsigned char> zip;
    const auto put16 = [&zip](std::uint16_t v) {
        zip.push_back(static_cast<unsigned char>(v));
        zip.push_back(static_cast<unsigned char>(v >> 8));
    };
    const auto put32 = [&zip](std::uint32_t v) {
        zip.push_back(static_cast<unsigned char>(v));
        zip.push_back(static_cast<unsigned char>(v >> 8));
        zip.push_back(static_cast<unsigned char>(v >> 16));
        zip.push_back(static_cast<unsigned char>(v >> 24));
    };
    const std::string name = "mod.ini";
    const std::string data = "x";
    const std::uint32_t crc = 0x8cdc1683u;
    put32(0x04034b50u); put16(20); put16(0); put16(0); put16(0); put16(0);
    put32(crc); put32(1); put32(1); put16(7); put16(0);
    zip.insert(zip.end(), name.begin(), name.end());
    zip.insert(zip.end(), data.begin(), data.end());
    const auto central_offset = static_cast<std::uint32_t>(zip.size());
    put32(0x02014b50u); put16(20); put16(20); put16(0); put16(0); put16(0); put16(0);
    put32(crc); put32(1); put32(1); put16(7); put16(0); put16(0); put16(0); put16(0);
    put32(0); put32(0);
    zip.insert(zip.end(), name.begin(), name.end());
    const auto central_size = static_cast<std::uint32_t>(zip.size()) - central_offset;
    put32(0x06054b50u); put16(0); put16(0); put16(1); put16(1);
    put32(central_size); put32(central_offset); put16(0);
    {
        std::ofstream output(root / "valid.zip", std::ios::binary);
        output.write(reinterpret_cast<const char*>(zip.data()), static_cast<std::streamsize>(zip.size()));
    }
    require(geode::read_zip_directory(root / "valid.zip", entries, error),
            "A valid stored ZIP archive should be parsed successfully: " + error);
    require(entries.size() == 1 && entries.front().info.path == "mod.ini" &&
            entries.front().crc32 == crc,
            "ZIP reader should expose validated central directory metadata.");
    const auto cancelled_staging = root / "cancelled-zip-staging";
    std::atomic_bool extraction_cancel{true};
    require(!geode::extract_zip_to_staging(root / "valid.zip", cancelled_staging,
                                            entries, error, {}, &extraction_cancel),
            "A pre-cancelled extraction must stop before creating staging data.");
    require(error == "Installation cancelled." &&
            !std::filesystem::exists(cancelled_staging),
            "Cancelled extraction must report cancellation and leave no staging directory.");

    const auto staging = root / "zip-staging";
    require(geode::extract_zip_to_staging(root / "valid.zip", staging, entries, error),
            "Stored ZIP entry should extract and pass CRC32: " + error);
    require(read_file(staging / "mod.ini") == "x",
            "Extracted ZIP file should contain the original data.");
    std::filesystem::remove_all(staging);

    // Raw Deflate ZIP containing "hello".
    std::vector<unsigned char> deflated;
    const auto d16 = [&deflated](std::uint16_t v) {
        deflated.push_back(static_cast<unsigned char>(v));
        deflated.push_back(static_cast<unsigned char>(v >> 8));
    };
    const auto d32 = [&deflated](std::uint32_t v) {
        deflated.push_back(static_cast<unsigned char>(v));
        deflated.push_back(static_cast<unsigned char>(v >> 8));
        deflated.push_back(static_cast<unsigned char>(v >> 16));
        deflated.push_back(static_cast<unsigned char>(v >> 24));
    };
    const std::string deflate_name = "hello.txt";
    const unsigned char compressed_data[] = {0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0x07, 0x00};
    const std::uint32_t hello_crc = 0x3610a686u;
    d32(0x04034b50u); d16(20); d16(0); d16(8); d16(0); d16(0);
    d32(hello_crc); d32(7); d32(5); d16(static_cast<std::uint16_t>(deflate_name.size())); d16(0);
    deflated.insert(deflated.end(), deflate_name.begin(), deflate_name.end());
    deflated.insert(deflated.end(), std::begin(compressed_data), std::end(compressed_data));
    const auto deflate_central_offset = static_cast<std::uint32_t>(deflated.size());
    d32(0x02014b50u); d16(20); d16(20); d16(0); d16(8); d16(0); d16(0);
    d32(hello_crc); d32(7); d32(5); d16(static_cast<std::uint16_t>(deflate_name.size()));
    d16(0); d16(0); d16(0); d16(0); d32(0); d32(0);
    deflated.insert(deflated.end(), deflate_name.begin(), deflate_name.end());
    const auto deflate_central_size = static_cast<std::uint32_t>(deflated.size()) - deflate_central_offset;
    d32(0x06054b50u); d16(0); d16(0); d16(1); d16(1);
    d32(deflate_central_size); d32(deflate_central_offset); d16(0);
    {
        std::ofstream output(root / "deflate.zip", std::ios::binary);
        output.write(reinterpret_cast<const char*>(deflated.data()),
                     static_cast<std::streamsize>(deflated.size()));
    }
    std::vector<geode::ZipArchiveEntry> deflate_entries;
    require(geode::read_zip_directory(root / "deflate.zip", deflate_entries, error),
            "A valid Deflate ZIP archive should be parsed: " + error);
    require(geode::extract_zip_to_staging(root / "deflate.zip", root / "deflate-staging",
                                           deflate_entries, error),
            "Deflate ZIP entry should extract and pass CRC32: " + error);
    require(read_file(root / "deflate-staging" / "hello.txt") == "hello",
            "Deflate extraction should reproduce the original file content.");
    std::filesystem::remove_all(root / "deflate-staging");

    auto corrupted = zip;
    corrupted[30 + name.size()] = 'z';
    {
        std::ofstream output(root / "corrupt.zip", std::ios::binary);
        output.write(reinterpret_cast<const char*>(corrupted.data()),
                     static_cast<std::streamsize>(corrupted.size()));
    }
    std::vector<geode::ZipArchiveEntry> corrupt_entries;
    require(geode::read_zip_directory(root / "corrupt.zip", corrupt_entries, error),
            "ZIP directory should parse before payload CRC is checked.");
    require(!geode::extract_zip_to_staging(root / "corrupt.zip", root / "bad-staging",
                                           corrupt_entries, error),
            "Corrupted ZIP payload must fail CRC32 validation.");
    require(!std::filesystem::exists(root / "bad-staging"),
            "Failed extraction must remove the staging directory.");
}

void test_archive_safety_validation() {
    std::string error;
    std::vector<geode::ArchiveEntryInfo> entries{
        {"mod.ini", 120, 120, 0, false, false, false},
        {"assets/icon.png", 200, 1000, 8, false, false, false},
        {"assets/", 0, 0, 0, true, false, false}
    };
    require(geode::validate_archive_entries(entries, error),
            "A normal archive manifest should pass safety validation.");

    const std::vector<std::string> unsafe_paths{
        "../outside.txt", "folder/../../outside.txt", "/absolute.txt",
        "\\\\server\\share.txt", "C:\\Windows\\file.dll",
        "folder\\..\\outside.txt", "folder/CON.txt", "folder/name:stream"
    };
    for (const auto& path : unsafe_paths) {
        entries = {{path, 10, 10, 0, false, false, false}};
        require(!geode::validate_archive_entries(entries, error),
                "Unsafe archive path should be rejected: " + path);
    }

    entries = {
        {"Assets/Icon.png", 100, 200, 8, false, false, false},
        {"assets/icon.PNG", 100, 200, 8, false, false, false}
    };
    require(!geode::validate_archive_entries(entries, error),
            "Case-insensitive duplicate paths should be rejected.");

    entries = {{"link", 0, 0, 0, false, true, false}};
    require(!geode::validate_archive_entries(entries, error),
            "Symbolic links in archives should be rejected.");
    entries = {{"encrypted.bin", 10, 10, 0, false, false, true}};
    require(!geode::validate_archive_entries(entries, error),
            "Encrypted archive entries should be rejected.");
    entries = {{"unsupported.bin", 10, 20, 12, false, false, false}};
    require(!geode::validate_archive_entries(entries, error),
            "Unsupported compression methods should be rejected.");

    geode::ArchiveExtractionLimits limits;
    limits.max_entries = 1;
    entries = {
        {"one.txt", 10, 10, 0, false, false, false},
        {"two.txt", 10, 10, 0, false, false, false}
    };
    require(!geode::validate_archive_entries(entries, error, limits),
            "Archive entry count limit should be enforced.");

    limits = {};
    limits.max_single_file_bytes = 8;
    entries = {{"large.bin", 10, 9, 8, false, false, false}};
    require(!geode::validate_archive_entries(entries, error, limits),
            "Per-file uncompressed size limit should be enforced.");

    limits = {};
    limits.max_total_uncompressed_bytes = 15;
    entries = {
        {"first.bin", 10, 10, 0, false, false, false},
        {"second.bin", 10, 10, 0, false, false, false}
    };
    require(!geode::validate_archive_entries(entries, error, limits),
            "Total uncompressed size limit should be enforced.");

    limits = {};
    limits.max_compression_ratio = 10;
    entries = {{"bomb.bin", 1, 11, 8, false, false, false}};
    require(!geode::validate_archive_entries(entries, error, limits),
            "Compression ratio limit should be enforced.");
}

void test_catalog_loading(const std::filesystem::path& root) {
    const auto index = root / "catalog" / "index.ini";
    write_file(index,
        "# Local catalog test\n"
        "[mod]\n"
        "id=sample.first\n"
        "name=First Entry\n"
        "version=1.2.0\n"
        "author=Test Author\n"
        "description=First description\n"
        "[mod]\n"
        "id=sample.first\n"
        "name=Duplicate ID\n"
        "version=2.0.0\n"
        "author=Test Author\n"
        "[mod]\n"
        "id=bad..identifier\n"
        "name=Invalid ID\n"
        "version=1.0.0\n"
        "author=Test Author\n"
        "[mod]\n"
        "id=sample.second\n"
        "name=Second Entry\n"
        "version=not-a-version\n"
        "author=Test Author\n");

    geode::CatalogManager catalog(index);
    const auto entries = catalog.load();
    require(entries.size() == 1, "Catalog should reject invalid and duplicate entries.");
    require(entries[0].id == "sample.first", "Catalog should retain the valid entry.");
    require(entries[0].author == "Test Author", "Catalog should parse the author.");
    require(entries[0].description == "First description",
            "Catalog should parse the description.");

    write_file(index,
        "[mod]\n"
        "id=sample.package\n"
        "name=Package Metadata\n"
        "version=1.0.0\n"
        "author=Test Author\n"
        "package_url=https://example.com/sample.zip\n"
        "sha256=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
        "[mod]\n"
        "id=sample.badchecksum\n"
        "name=Bad Checksum\n"
        "version=1.0.0\n"
        "author=Test Author\n"
        "package_url=https://example.com/bad.zip\n"
        "sha256=not-a-sha256\n"
        "[mod]\n"
        "id=sample.incomplete\n"
        "name=Incomplete Package Data\n"
        "version=1.0.0\n"
        "author=Test Author\n"
        "package_url=https://example.com/incomplete.zip\n");
    const auto package_entries = catalog.load();
    require(package_entries.size() == 1,
            "Catalog should reject invalid or incomplete package integrity metadata.");
    require(package_entries[0].package_url == "https://example.com/sample.zip",
            "Catalog should parse the HTTPS package URL.");
    require(package_entries[0].sha256.size() == 64,
            "Catalog should parse a 64-character SHA-256 digest.");
}

void test_logging(const std::filesystem::path& root) {
    const auto log_file = root / "logs" / "gmdmode.log";
    require(geode::Logger::set_file(log_file), "Logger should create its log directory and file.");
    geode::Logger::write(geode::LogLevel::info, "Test startup message");
    geode::Logger::write(geode::LogLevel::error, "Test error message");

    const auto entries = geode::Logger::entries();
    require(entries.size() == 2, "Logger should retain entries in memory.");
    require(entries[0].find("[INFO] Test startup message") != std::string::npos,
            "Info log entry should include its level and message.");
    require(entries[1].find("[ERROR] Test error message") != std::string::npos,
            "Error log entry should include its level and message.");
    require(read_file(log_file).find("Test error message") != std::string::npos,
            "Logger should persist entries to its log file.");

    require(geode::Logger::clear(), "Logger should clear its file.");
    require(geode::Logger::entries().empty(), "Logger clear should empty in-memory history.");
    require(read_file(log_file).empty(), "Logger clear should truncate the log file.");
}

void test_discovery_and_metadata(const std::filesystem::path& root) {
    const auto mod_dir = root / "example";
    write_file(mod_dir / "mod.ini",
        "# Example mod\n"
        "id = example.hello\n"
        "name = Hello Mod\n"
        "version = 1.2.3\n"
        "description = A test mod\n"
        "enabled = true\n");

    geode::ModManager manager(root);
    const auto mods = manager.discover();

    require(mods.size() == 1, "Discovery should find one valid mod.");
    require(mods[0].id == "example.hello", "Mod ID was not parsed.");
    require(mods[0].name == "Hello Mod", "Mod name was not parsed.");
    require(mods[0].version == "1.2.3", "Mod version was not parsed.");
    require(mods[0].description == "A test mod", "Mod description was not parsed.");
    require(mods[0].enabled, "Enabled state should be true.");
}

void test_enable_and_disable(const std::filesystem::path& root) {
    const auto mod_dir = root / "toggle";
    const auto manifest = mod_dir / "mod.ini";
    write_file(manifest,
        "# Keep this comment\n"
        "id=example.toggle\n"
        "name=Toggle Mod\n"
        "version=1.0.0\n");

    geode::ModManager manager(root);
    require(manager.set_enabled("example.toggle", true), "Enabling the mod should succeed.");
    auto mods = manager.discover();
    require(mods.size() == 1 && mods[0].enabled, "Enabled state should be saved.");

    auto contents = read_file(manifest);
    require(contents.find("# Keep this comment") != std::string::npos,
            "Updating metadata should preserve comments.");
    require(contents.find("enabled=true") != std::string::npos,
            "The enabled flag should be appended when missing.");
    require(!std::filesystem::exists(manifest.string() + ".tmp"),
            "Temporary file should be cleaned up after replacement.");

    require(manager.set_enabled("example.toggle", false), "Disabling the mod should succeed.");
    mods = manager.discover();
    require(mods.size() == 1 && !mods[0].enabled, "Disabled state should be saved.");
    require(read_file(manifest).find("enabled=false") != std::string::npos,
            "The disabled flag should be persisted.");
}



void write_test_zip(const std::filesystem::path& path,
                    const std::string& entry_name,
                    const std::string& contents) {
    std::vector<unsigned char> bytes;
    const auto put16 = [&bytes](std::uint16_t value) {
        bytes.push_back(static_cast<unsigned char>(value));
        bytes.push_back(static_cast<unsigned char>(value >> 8));
    };
    const auto put32 = [&bytes](std::uint32_t value) {
        for (int shift = 0; shift < 32; shift += 8)
            bytes.push_back(static_cast<unsigned char>(value >> shift));
    };
    const auto crc = static_cast<std::uint32_t>(
        crc32(0L, reinterpret_cast<const Bytef*>(contents.data()),
              static_cast<uInt>(contents.size())));
    put32(0x04034b50u); put16(20); put16(0); put16(0); put16(0); put16(0);
    put32(crc); put32(static_cast<std::uint32_t>(contents.size()));
    put32(static_cast<std::uint32_t>(contents.size()));
    put16(static_cast<std::uint16_t>(entry_name.size())); put16(0);
    bytes.insert(bytes.end(), entry_name.begin(), entry_name.end());
    bytes.insert(bytes.end(), contents.begin(), contents.end());
    const auto central_offset = static_cast<std::uint32_t>(bytes.size());
    put32(0x02014b50u); put16(20); put16(20); put16(0); put16(0); put16(0); put16(0);
    put32(crc); put32(static_cast<std::uint32_t>(contents.size()));
    put32(static_cast<std::uint32_t>(contents.size()));
    put16(static_cast<std::uint16_t>(entry_name.size()));
    put16(0); put16(0); put16(0); put16(0); put32(0); put32(0);
    bytes.insert(bytes.end(), entry_name.begin(), entry_name.end());
    const auto central_size = static_cast<std::uint32_t>(bytes.size()) - central_offset;
    put32(0x06054b50u); put16(0); put16(0); put16(1); put16(1);
    put32(central_size); put32(central_offset); put16(0);
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
    if (!output) throw std::runtime_error("Could not write test ZIP.");
}

void test_catalog_package_install(const std::filesystem::path& root) {
    const auto staging_parent = root / "staging";
    std::filesystem::create_directories(staging_parent);
    const auto archive = root / "catalog-package.zip";
    write_test_zip(archive, "mod.ini",
        "id=sample.catalogzip\n"
        "name=Catalog ZIP Mod\n"
        "version=1.4.0\n"
        "enabled=true\n");
    geode::CatalogEntry entry;
    entry.id = "sample.catalogzip";
    entry.name = "Catalog ZIP Mod";
    entry.version = "1.4.0";

    geode::ModManager manager(root / "managed-mods");
    std::string error;
    std::atomic_bool cancel{true};
    require(!geode::install_catalog_package_from_archive(
                entry, archive, manager, staging_parent, error, {}, &cancel),
            "A pre-cancelled package install must stop before extraction.");
    require(error == "Installation cancelled.",
            "Cancelled package installation should report a distinct cancellation result.");
    require(std::filesystem::is_empty(staging_parent),
            "Cancellation before extraction must not leave staging files.");
    cancel.store(false);
    require(geode::install_catalog_package_from_archive(
                entry, archive, manager, staging_parent, error),
            "A matching catalog ZIP package should install: " + error);
    const auto mods = manager.discover();
    require(mods.size() == 1 && mods[0].id == entry.id,
            "Catalog ZIP package should appear in installed mods.");
    require(!mods[0].enabled,
            "Catalog ZIP installation must force the mod to disabled state.");
    require(std::filesystem::is_empty(staging_parent),
            "Successful package installation should clean its staging directory.");

    entry.version = "9.9.9";
    require(!geode::install_catalog_package_from_archive(
                entry, archive, manager, staging_parent, error),
            "A package whose version differs from the catalog must be rejected.");
    require(std::filesystem::is_empty(staging_parent),
            "Rejected package should clean its staging directory.");
}

void test_install_and_remove(const std::filesystem::path& root) {
    const auto source = root / "package";
    const auto managed = root / "managed-mods";
    write_file(source / "mod.ini",
        "id=sample.installed\n"
        "name=Installed Mod\n"
        "version=2.1.0\n"
        "enabled=true\n");
    write_file(source / "assets" / "readme.txt", "package content");

    geode::ModManager manager(managed);
    require(manager.install_from_directory(source),
            "A valid mod package should install.");
    auto mods = manager.discover();
    require(mods.size() == 1 && mods[0].id == "sample.installed",
            "Installed mod should appear in discovery.");
    require(!mods[0].enabled,
            "Newly installed mods must be disabled by default.");
    require(read_file(managed / "sample.installed" / "assets" / "readme.txt") ==
                "package content",
            "Nested package files should be copied.");

    require(!manager.install_from_directory(source),
            "Installing a duplicate mod ID must be rejected.");
    require(manager.remove_mod("sample.installed"),
            "An installed mod should be removable.");
    require(manager.discover().empty(),
            "Removed mod should no longer appear in discovery.");
    require(!std::filesystem::exists(managed / "sample.installed"),
            "Removed mod directory should no longer exist.");
    require(!manager.remove_mod("sample.installed"),
            "Removing an unknown mod should fail.");
}

void test_discovery_is_sorted_by_name(const std::filesystem::path& root) {
    write_file(root / "zulu" / "mod.ini",
        "id=sample.zulu\nname=Zulu Mod\nversion=1.0.0\n");
    write_file(root / "alpha" / "mod.ini",
        "id=sample.alpha\nname=Alpha Mod\nversion=1.0.0\n");
    write_file(root / "bravo" / "mod.ini",
        "id=sample.bravo\nname=bravo Mod\nversion=1.0.0\n");

    geode::ModManager manager(root);
    const auto mods = manager.discover();
    require(mods.size() == 3, "All valid installed mods should be discovered.");
    require(mods[0].id == "sample.alpha" &&
            mods[1].id == "sample.bravo" &&
            mods[2].id == "sample.zulu",
            "Installed mods should be listed alphabetically by name, ignoring case.");
}

void test_invalid_ids_versions_and_duplicates(const std::filesystem::path& root) {
    write_file(root / "valid" / "mod.ini",
        "id=sample.valid_mod\nname=Valid Mod\nversion=1.2.3\n");
    write_file(root / "duplicate" / "mod.ini",
        "id=sample.valid_mod\nname=Duplicate Mod\nversion=2.0.0\n");
    write_file(root / "bad-id" / "mod.ini",
        "id=bad..identifier\nname=Bad ID\nversion=1.0.0\n");
    write_file(root / "bad-version" / "mod.ini",
        "id=sample.badversion\nname=Bad Version\nversion=1..2\n");
    write_file(root / "bad-version-text" / "mod.ini",
        "id=sample.textversion\nname=Text Version\nversion=one.two\n");

    geode::ModManager manager(root);
    const auto mods = manager.discover();

    require(mods.size() == 1,
            "Only one valid entry should remain after invalid and duplicate entries are skipped.");
    require(mods[0].id == "sample.valid_mod",
            "The valid mod ID should be retained.");
    require(!manager.set_enabled("bad..identifier", true),
            "An invalid ID must not be accepted by set_enabled.");
}

void test_missing_and_incomplete_mods(const std::filesystem::path& root) {
    write_file(root / "invalid" / "mod.ini",
        "id=example.invalid\n"
        "name=Missing Version\n");

    geode::ModManager manager(root);
    require(manager.discover().empty(), "Incomplete metadata should be skipped.");
    require(!manager.set_enabled("does.not.exist", true),
            "Updating an unknown mod should fail.");
}


#ifdef _WIN32
void test_native_mod_load_and_unload(const std::filesystem::path& root,
                                     const std::filesystem::path& source_dll) {
    const auto mod_dir = root / "example.hello";
    const auto binary_dir = mod_dir / "bin";
    std::filesystem::create_directories(binary_dir);
    const auto target_dll = binary_dir / "example.hello.dll";
    require(std::filesystem::is_regular_file(source_dll),
            "The example native test DLL was not built.");
    std::filesystem::copy_file(
        source_dll, target_dll, std::filesystem::copy_options::overwrite_existing);

    geode::ModInfo mod;
    mod.id = "example.hello";
    mod.name = "Hello Mod";
    mod.version = "1.0.0";
    mod.directory = mod_dir.string();
    mod.enabled = true;

    geode::NativeModLoader loader;
    require(loader.load(mod), "The native test DLL should load successfully.");
    require(loader.is_loaded(mod.id), "The loaded DLL should be registered.");
    require(loader.unload(mod.id), "The native test DLL should unload successfully.");
    require(!loader.is_loaded(mod.id), "The DLL should no longer be registered after unload.");
}
#endif

} // namespace

int main(int argc, char** argv) {
    const auto root = std::filesystem::temp_directory_path() / "geode_mod_manager_tests";
    try {
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);

        test_archive_safety_validation();
        test_zip_directory_reader(root);
        test_catalog_loading(root / "catalog-tests");
        test_sha256_file(root / "integrity");
        test_logging(root / "logger");
        test_discovery_and_metadata(root / "discovery");
        test_enable_and_disable(root / "toggle");
        test_install_and_remove(root / "install-remove");
        test_catalog_package_install(root / "catalog-package");
        test_invalid_ids_versions_and_duplicates(root / "validation");
        test_discovery_is_sorted_by_name(root / "sorted-discovery");
        test_missing_and_incomplete_mods(root / "invalid");
#ifdef _WIN32
        require(argc >= 2, "CTest must provide the example native DLL path.");
        test_native_mod_load_and_unload(root / "native", std::filesystem::path(argv[1]));
#endif

        std::filesystem::remove_all(root);
        std::cout << "All ModManager tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
        std::cerr << "Test failure: " << error.what() << '\n';
        return 1;
    }
}
