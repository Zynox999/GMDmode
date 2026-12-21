#include "geode/remote_catalog.hpp"

#include "geode/catalog.hpp"
#include "geode/logger.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace geode {

bool refresh_remote_catalog(const std::filesystem::path& cache_file) {
#ifdef _WIN32
    // Keep the source fixed to the project's HTTPS metadata index. Catalog data
    // is text only; this function never downloads or executes mod binaries.
    HINTERNET session = WinHttpOpen(L"GMDmode/1.0",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;

    HINTERNET connection = WinHttpConnect(
        session, L"raw.githubusercontent.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection) {
        WinHttpCloseHandle(session);
        return false;
    }

    HINTERNET request = WinHttpOpenRequest(connection, L"GET",
        L"/Zynox999/GMDmode/main/catalog/index.ini",
        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);
    if (!request) {
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return false;
    }

    bool ok = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(request, nullptr);

    DWORD status = 0;
    DWORD status_size = sizeof(status);
    if (ok) {
        ok = WinHttpQueryHeaders(request,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
            WINHTTP_NO_HEADER_INDEX) && status == 200;
    }

    std::string contents;
    constexpr std::size_t max_index_size = 1024 * 1024;
    while (ok) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request, &available)) {
            ok = false;
            break;
        }
        if (available == 0) break;
        if (contents.size() + available > max_index_size) {
            ok = false;
            break;
        }
        const auto old_size = contents.size();
        contents.resize(old_size + available);
        DWORD received = 0;
        if (!WinHttpReadData(request, contents.data() + old_size,
                             available, &received) || received == 0) {
            contents.resize(old_size);
            ok = false;
            break;
        }
        contents.resize(old_size + received);
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    if (!ok || contents.empty()) return false;

    std::error_code error;
    const auto parent = cache_file.parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, error);
    if (error) return false;

    auto temporary = cache_file;
    temporary += ".download.tmp";
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) return false;
        output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        output.flush();
        if (!output) {
            output.close();
            std::filesystem::remove(temporary, error);
            return false;
        }
    }

    const CatalogManager validator(temporary);
    if (validator.load().empty()) {
        std::filesystem::remove(temporary, error);
        return false;
    }

    if (!MoveFileExW(temporary.c_str(), cache_file.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(temporary, error);
        return false;
    }
    Logger::write(LogLevel::info, "Remote catalog metadata updated successfully.");
    return true;
#else
    (void)cache_file;
    return false;
#endif
}

} // namespace geode
