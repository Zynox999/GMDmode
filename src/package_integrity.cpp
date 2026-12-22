#include "geode/package_integrity.hpp"
#include <algorithm>
#include <atomic>
#include <array>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#else
#include <openssl/evp.h>
#endif
namespace geode {
bool is_allowed_package_url(const std::string& url) {
    constexpr const char* prefix = "https://";
    if (url.size() <= 8 || url.compare(0, 8, prefix) != 0) return false;
    const auto end = url.find_first_of("/?#", 8);
    const auto authority = url.substr(8, end == std::string::npos ? std::string::npos : end - 8);
    if (authority.empty() || authority.find('@') != std::string::npos) return false;
    std::string host = authority;
    const auto colon = host.find(':');
    if (colon != std::string::npos) {
        if (host.substr(colon) != ":443") return false;
        host.resize(colon);
    }
    std::transform(host.begin(), host.end(), host.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return host == "github.com" || host == "objects.githubusercontent.com" ||
           host == "release-assets.githubusercontent.com";
}

bool sha256_file(const std::filesystem::path& file, std::string& digest) {
    digest.clear();
    std::ifstream input(file, std::ios::binary);
    if (!input) return false;
    constexpr std::size_t buffer_size = 64 * 1024;
    std::array<char, buffer_size> buffer{};
#ifdef _WIN32
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    DWORD object_size = 0, returned = 0;
    std::vector<UCHAR> object;
    std::array<UCHAR, 32> bytes{};
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return false;
    bool ok = BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH,
        reinterpret_cast<PUCHAR>(&object_size), sizeof(object_size), &returned, 0) >= 0 && object_size > 0;
    if (ok) {
        object.resize(object_size);
        ok = BCryptCreateHash(algorithm, &hash, object.data(), object_size, nullptr, 0, 0) >= 0;
    }
    while (ok && input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto count = input.gcount();
        if (count > 0) ok = BCryptHashData(hash, reinterpret_cast<PUCHAR>(buffer.data()), static_cast<ULONG>(count), 0) >= 0;
    }
    ok = ok && input.eof();
    if (ok) ok = BCryptFinishHash(hash, bytes.data(), static_cast<ULONG>(bytes.size()), 0) >= 0;
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!ok) return false;
    std::ostringstream output;
    output << std::hex << std::setfill('0');
    for (const auto byte : bytes) output << std::setw(2) << static_cast<unsigned int>(byte);
    digest = output.str();
    return true;
#else
    EVP_MD_CTX* context = EVP_MD_CTX_new();
    if (!context) return false;
    bool ok = EVP_DigestInit_ex(context, EVP_sha256(), nullptr) == 1;
    while (ok && input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto count = input.gcount();
        if (count > 0) ok = EVP_DigestUpdate(context, buffer.data(), static_cast<std::size_t>(count)) == 1;
    }
    ok = ok && input.eof();
    std::array<unsigned char, 32> bytes{};
    unsigned int size = 0;
    if (ok) ok = EVP_DigestFinal_ex(context, bytes.data(), &size) == 1 && size == bytes.size();
    EVP_MD_CTX_free(context);
    if (!ok) return false;
    std::ostringstream output;
    output << std::hex << std::setfill('0');
    for (const auto byte : bytes) output << std::setw(2) << static_cast<unsigned int>(byte);
    digest = output.str();
    return true;
#endif
}


bool verify_sha256_file(const std::filesystem::path& file, const std::string& expected_sha256) {
    if (expected_sha256.size() != 64) return false;
    std::string normalized;
    normalized.reserve(expected_sha256.size());
    for (const unsigned char c : expected_sha256) {
        if (!std::isxdigit(c)) return false;
        normalized.push_back(static_cast<char>(std::tolower(c)));
    }
    std::string actual;
    return sha256_file(file, actual) && actual == normalized;
}

bool download_verified_package_https(const std::string& url,
    const std::string& expected_sha256, const std::filesystem::path& destination,
    std::uint64_t max_bytes,
    const std::function<void(std::uint64_t, std::uint64_t)>& progress,
    const std::atomic_bool* cancel) {
    if (!is_allowed_package_url(url) || expected_sha256.size() != 64 || max_bytes == 0)
        return false;
    for (const unsigned char c : expected_sha256) {
        if (!std::isxdigit(c)) return false;
    }
#ifdef _WIN32
    static std::atomic<unsigned long long> sequence{0};
    std::error_code error;
    const auto parent = destination.parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, error);
    if (error) return false;

    std::filesystem::path staging;
    HANDLE reservation = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 8 && reservation == INVALID_HANDLE_VALUE; ++attempt) {
        staging = destination;
        staging += L".verified." + std::to_wstring(GetCurrentProcessId()) + L"." +
            std::to_wstring(GetTickCount64()) + L"." +
            std::to_wstring(sequence.fetch_add(1, std::memory_order_relaxed));
        reservation = CreateFileW(staging.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_TEMPORARY, nullptr);
    }
    if (reservation == INVALID_HANDLE_VALUE) return false;
    CloseHandle(reservation);

    bool ok = download_package_https(url, staging, max_bytes, progress, cancel) &&
              verify_sha256_file(staging, expected_sha256);
    if (ok) {
        ok = MoveFileExW(staging.c_str(), destination.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    }
    if (!ok) std::filesystem::remove(staging, error);
    return ok;
#else
    (void)destination;
    (void)max_bytes;
    return false;
#endif
}

bool download_package_https(const std::string& url, const std::filesystem::path& destination,
                            std::uint64_t max_bytes,
                            const std::function<void(std::uint64_t, std::uint64_t)>& progress,
                            const std::atomic_bool* cancel) {
    if (cancel && cancel->load(std::memory_order_relaxed)) return false;
    if (!is_allowed_package_url(url) || max_bytes == 0) return false;
#ifdef _WIN32
    if (url.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~:/?#[]@!$&'()*+,;=%") != std::string::npos)
        return false;
    const std::wstring wide_url(url.begin(), url.end());
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwSchemeLength = static_cast<DWORD>(-1);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wide_url.c_str(), static_cast<DWORD>(wide_url.size()), 0, &parts) ||
        parts.nScheme != INTERNET_SCHEME_HTTPS || parts.nPort != INTERNET_DEFAULT_HTTPS_PORT)
        return false;
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    if (path.empty()) path = L"/";

    HINTERNET session = WinHttpOpen(L"GMDmode/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    WinHttpSetTimeouts(session, 15000, 15000, 15000, 30000);
    HINTERNET connection = WinHttpConnect(session, parts.lpszHostName, parts.nPort, 0);
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path.c_str(),
        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    bool ok = request != nullptr;
    if (ok) {
        DWORD redirect_policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        ok = WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY,
                              &redirect_policy, sizeof(redirect_policy)) != 0;
    }
    if (ok) ok = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr);
    DWORD status = 0, status_size = sizeof(status);
    if (ok) ok = WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size, WINHTTP_NO_HEADER_INDEX) && status == 200;

    std::error_code error;
    const auto parent = destination.parent_path();
    if (ok && !parent.empty()) std::filesystem::create_directories(parent, error);
    if (error) ok = false;
    auto temporary = destination;
    temporary += ".part";
    if (ok) {
        std::filesystem::remove(temporary, error);
        error.clear();
    }
    std::ofstream output;
    if (ok) {
        output.open(temporary, std::ios::binary | std::ios::trunc);
        ok = static_cast<bool>(output);
    }
    DWORD content_length = 0;
    DWORD content_length_size = sizeof(content_length);
    const bool has_content_length = ok &&
        WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &content_length, &content_length_size,
            WINHTTP_NO_HEADER_INDEX) != 0;
    const std::uint64_t expected_total = has_content_length
        ? static_cast<std::uint64_t>(content_length) : 0;
    // Reject an oversized response before writing its body. The streaming
    // max_bytes check below remains necessary for missing or dishonest headers.
    if (has_content_length && expected_total > max_bytes) ok = false;
    const auto report_progress = [&](std::uint64_t received) {
        if (progress) {
            try { progress(received, expected_total); } catch (...) {}
        }
    };
    std::uint64_t total = 0;
    report_progress(0);
    while (ok) {
        if (cancel && cancel->load(std::memory_order_relaxed)) { ok = false; break; }
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request, &available)) { ok = false; break; }
        if (available == 0) break;
        if (static_cast<std::uint64_t>(available) > max_bytes - total) { ok = false; break; }
        std::vector<char> chunk(available);
        DWORD received = 0;
        if (!WinHttpReadData(request, chunk.data(), available, &received) || received == 0) {
            ok = false; break;
        }
        output.write(chunk.data(), static_cast<std::streamsize>(received));
        if (!output) { ok = false; break; }
        total += received;
        report_progress(total);
    }
    // A successful HTTP status is not enough: when Content-Length is
    // present, reject truncated or overlong bodies before publishing the file.
    if (cancel && cancel->load(std::memory_order_relaxed)) ok = false;
    if (ok && has_content_length && total != expected_total) ok = false;
    if (output.is_open()) {
        output.flush();
        if (!output) ok = false;
        output.close();
    }
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    if (!ok || total == 0) {
        std::filesystem::remove(temporary, error);
        return false;
    }
    if (!MoveFileExW(temporary.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::filesystem::remove(temporary, error);
        return false;
    }
    return true;
#else
    (void)destination;
    (void)max_bytes;
    return false;
#endif
}
} // namespace geode
