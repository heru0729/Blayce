#include "download_manager.h"

#include "hub_messages.h"

#include <bcrypt.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <thread>
#include <vector>

namespace nexus::hub {
namespace {

std::wstring widen_utf8(const std::string& value)
{
    if (value.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, value.data(),
                                           static_cast<int>(value.size()),
                                           nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(),
                        static_cast<int>(value.size()), result.data(), length);
    return result;
}

bool supported_http_url(const std::wstring& url)
{
    URL_COMPONENTS components{};
    components.dwStructSize = sizeof(components);
    components.dwHostNameLength = static_cast<DWORD>(-1);
    components.dwUrlPathLength = static_cast<DWORD>(-1);
    components.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0,
                         &components)) {
        return false;
    }
    if (components.nScheme != INTERNET_SCHEME_HTTP &&
        components.nScheme != INTERNET_SCHEME_HTTPS) {
        return false;
    }
    return components.dwHostNameLength != 0;
}
std::wstring sanitize_filename(std::wstring name)
{
    const std::wstring invalid = L"<>:\"/\\|?*";
    for (wchar_t& character : name) {
        if (character < 32 || invalid.find(character) != std::wstring::npos) {
            character = L'_';
        }
    }
    while (!name.empty() && (name.back() == L'.' || name.back() == L' ')) {
        name.pop_back();
    }
    if (name.empty()) {
        name = L"model.gguf";
    }
    return name;
}

std::wstring filename_from_url(const std::wstring& url)
{
    URL_COMPONENTS components{};
    components.dwStructSize = sizeof(components);
    components.dwHostNameLength = static_cast<DWORD>(-1);
    components.dwUrlPathLength = static_cast<DWORD>(-1);
    components.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0,
                         &components)) {
        return L"model.gguf";
    }
    std::wstring path(components.lpszUrlPath, components.dwUrlPathLength);
    if (components.lpszExtraInfo != nullptr && components.dwExtraInfoLength > 0) {
        path.append(components.lpszExtraInfo, components.dwExtraInfoLength);
    }
    const std::size_t slash = path.find_last_of(L'/');
    std::wstring name =
        slash == std::wstring::npos ? path : path.substr(slash + 1);
    if (name.empty()) {
        name = L"model.gguf";
    }
    return sanitize_filename(name);
}

void post_progress(HWND notify, std::uint64_t downloaded, std::uint64_t total,
                   const std::wstring& status)
{
    if (notify == nullptr) {
        return;
    }
    auto* progress = new DownloadProgress{downloaded, total, status, false};
    if (!PostMessageW(notify, WM_APP_DOWNLOAD_PROGRESS, 0,
                      reinterpret_cast<LPARAM>(progress))) {
        delete progress;
    }
}

void post_done(HWND notify, const std::wstring& status)
{
    if (notify == nullptr) {
        return;
    }
    auto* text = new std::wstring(status);
    if (!PostMessageW(notify, WM_APP_DOWNLOAD_DONE, 0,
                      reinterpret_cast<LPARAM>(text))) {
        delete text;
    }
}

std::string hex_lower(const unsigned char* data, std::size_t size)
{
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string result;
    result.resize(size * 2);
    for (std::size_t i = 0; i < size; ++i) {
        result[i * 2] = kDigits[data[i] >> 4U];
        result[i * 2 + 1] = kDigits[data[i] & 0x0FU];
    }
    return result;
}

std::string lower_ascii(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char character) {
                       return static_cast<char>(std::tolower(character));
                   });
    return value;
}

} // namespace

struct DownloadManager::Impl {
    std::thread thread;
    std::atomic<bool> pause_requested{false};
    std::atomic<bool> cancel_requested{false};
    std::atomic<bool> busy{false};
    HWND notify = nullptr;

    ~Impl()
    {
        cancel_requested.store(true);
        if (thread.joinable()) {
            thread.join();
        }
    }

    void run(std::string url_utf8, std::filesystem::path directory,
             std::string expected_hash)
    {
        busy.store(true);
        const std::wstring url = widen_utf8(url_utf8);
        if (!supported_http_url(url)) {
            post_done(notify, L"Only http:// and https:// download URLs are supported");
            busy.store(false);
            return;
        }
        const std::wstring filename = filename_from_url(url);
        const std::filesystem::path final_path = directory / filename;
        const std::filesystem::path partial_path =
            directory / (filename + L".part");

        std::string error;
        std::error_code ec;
        std::filesystem::create_directories(directory, ec);
        if (ec) {
            post_done(notify, L"Cannot create download directory: " +
                                  widen_utf8(ec.message()));
            busy.store(false);
            return;
        }
        if (std::filesystem::exists(final_path, ec)) {
            post_done(notify, L"Destination already exists: " + filename);
            busy.store(false);
            return;
        }

        std::uint64_t offset = 0;
        if (std::filesystem::exists(partial_path, ec)) {
            offset = std::filesystem::file_size(partial_path, ec);
            if (ec) {
                offset = 0;
            }
        }

        URL_COMPONENTS components{};
        components.dwStructSize = sizeof(components);
        components.dwHostNameLength = static_cast<DWORD>(-1);
        components.dwUrlPathLength = static_cast<DWORD>(-1);
        components.dwExtraInfoLength = static_cast<DWORD>(-1);
        if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0,
                             &components)) {
            post_done(notify, L"Invalid download URL");
            busy.store(false);
            return;
        }
        const std::wstring host(components.lpszHostName,
                                components.dwHostNameLength);
        std::wstring path(components.lpszUrlPath, components.dwUrlPathLength);
        if (components.lpszExtraInfo != nullptr &&
            components.dwExtraInfoLength > 0) {
            path.append(components.lpszExtraInfo,
                        components.dwExtraInfoLength);
        }
        const bool secure = components.nScheme == INTERNET_SCHEME_HTTPS;

        HINTERNET session = WinHttpOpen(
            L"NEXUS Hub/1.0.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (session == nullptr) {
            post_done(notify, L"WinHTTP initialization failed");
            busy.store(false);
            return;
        }
        WinHttpSetTimeouts(session, 30000, 30000, 30000, 30000);
        HINTERNET connection = WinHttpConnect(session, host.c_str(),
                                              components.nPort, 0);
        if (connection == nullptr) {
            WinHttpCloseHandle(session);
            post_done(notify, L"Cannot connect to " + host);
            busy.store(false);
            return;
        }
        HINTERNET request = WinHttpOpenRequest(
            connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0);
        if (request == nullptr) {
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            post_done(notify, L"Cannot create HTTP request");
            busy.store(false);
            return;
        }
        DWORD redirect_policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY,
                         &redirect_policy, sizeof(redirect_policy));

        if (offset > 0) {
            const std::wstring range =
                L"Range: bytes=" + std::to_wstring(offset) + L"-\r\n";
            WinHttpAddRequestHeaders(
                request, range.c_str(), static_cast<DWORD>(-1),
                WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
        }

        BOOL sent = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS,
                                       0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
        if (!sent || !WinHttpReceiveResponse(request, nullptr)) {
            const DWORD code = GetLastError();
            WinHttpCloseHandle(request);
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            post_done(notify, L"HTTP request failed (error " +
                                  std::to_wstring(code) + L")");
            busy.store(false);
            return;
        }

        DWORD status = 0;
        DWORD status_size = sizeof(status);
        WinHttpQueryHeaders(
            request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
            WINHTTP_NO_HEADER_INDEX);

        if (status == 416 && offset > 0) {
            WinHttpCloseHandle(request);
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            std::filesystem::rename(partial_path, final_path, ec);
            if (ec) {
                post_done(notify, L"Resume failed: " + widen_utf8(ec.message()));
            } else {
                post_done(notify, L"Downloaded: " + filename);
            }
            busy.store(false);
            return;
        }
        if (status != 200 && status != 206) {
            WinHttpCloseHandle(request);
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            post_done(notify, L"Server returned HTTP " +
                                  std::to_wstring(status));
            busy.store(false);
            return;
        }

        std::uint64_t content_length = 0;
        {
            wchar_t length_buffer[64]{};
            DWORD length_size = sizeof(length_buffer);
            if (WinHttpQueryHeaders(
                    request, WINHTTP_QUERY_CONTENT_LENGTH,
                    WINHTTP_HEADER_NAME_BY_INDEX, length_buffer, &length_size,
                    WINHTTP_NO_HEADER_INDEX)) {
                wchar_t* end = nullptr;
                content_length = _wcstoui64(length_buffer, &end, 10);
            }
        }
        const bool resuming = status == 206 && offset > 0;
        if (!resuming) {
            offset = 0;
        }
        const std::uint64_t total =
            content_length == 0 ? 0 : offset + content_length;

        std::ofstream output(partial_path,
                             std::ios::binary |
                                 (offset > 0 ? std::ios::app : std::ios::trunc));
        if (!output) {
            WinHttpCloseHandle(request);
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            post_done(notify, L"Cannot write partial download file");
            busy.store(false);
            return;
        }

        std::uint64_t downloaded = offset;
        std::vector<char> buffer(64 * 1024);
        auto last_update = std::chrono::steady_clock::now();
        bool failed = false;
        std::wstring failure;
        bool paused = false;

        for (;;) {
            if (cancel_requested.load()) {
                failed = true;
                failure = L"Download cancelled";
                break;
            }
            if (pause_requested.load()) {
                paused = true;
                break;
            }
            DWORD read = 0;
            if (!WinHttpReadData(request, buffer.data(),
                                 static_cast<DWORD>(buffer.size()), &read)) {
                const DWORD code = GetLastError();
                if (code == ERROR_WINHTTP_OPERATION_CANCELLED ||
                    code == ERROR_WINHTTP_CONNECTION_ERROR) {
                    failed = true;
                    failure = L"Connection closed before completion";
                } else {
                    failed = true;
                    failure = L"Read failed (error " + std::to_wstring(code) +
                              L")";
                }
                break;
            }
            if (read == 0) {
                break;
            }
            output.write(buffer.data(), static_cast<std::streamsize>(read));
            if (!output) {
                failed = true;
                failure = L"Failed to write download data";
                break;
            }
            downloaded += read;
            const auto now = std::chrono::steady_clock::now();
            if (now - last_update > std::chrono::milliseconds(120)) {
                post_progress(notify, downloaded, total,
                              L"Downloading " + filename);
                last_update = now;
            }
        }
        output.flush();
        output.close();

        WinHttpCloseHandle(request);
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);

        if (paused) {
            post_progress(notify, downloaded, total, L"Paused " + filename);
            post_done(notify, L"Paused: " + filename);
            busy.store(false);
            return;
        }
        if (failed) {
            std::filesystem::remove(partial_path, ec);
            post_done(notify, failure);
            busy.store(false);
            return;
        }
        if (total != 0 && downloaded < total) {
            post_done(notify, L"Download incomplete: " +
                                  std::to_wstring(downloaded) + L" / " +
                                  std::to_wstring(total) + L" bytes");
            busy.store(false);
            return;
        }

        if (!expected_hash.empty()) {
            const std::string actual = DownloadManager::sha256_file(partial_path, error);
            if (actual.empty()) {
                post_done(notify, L"Checksum failed: " + widen_utf8(error));
                busy.store(false);
                return;
            }
            if (lower_ascii(actual) != lower_ascii(expected_hash)) {
                std::filesystem::remove(partial_path, ec);
                post_done(notify,
                          L"Checksum mismatch. Expected " +
                              widen_utf8(expected_hash) + L", got " +
                              widen_utf8(actual) + L". Partial file removed; "
                              L"download again from a trusted source.");
                busy.store(false);
                return;
            }
        }

        std::filesystem::remove(final_path, ec);
        std::filesystem::rename(partial_path, final_path, ec);
        if (ec) {
            post_done(notify, L"Rename failed: " + widen_utf8(ec.message()));
            busy.store(false);
            return;
        }
        post_progress(notify, downloaded, downloaded, L"Downloaded " + filename);
        post_done(notify, L"Downloaded: " + filename);
        busy.store(false);
    }
};

DownloadManager::DownloadManager() : impl_(std::make_unique<Impl>()) {}

DownloadManager::~DownloadManager() = default;

bool DownloadManager::start(const std::string& url,
                            const std::filesystem::path& directory,
                            const std::string& expected_sha256, HWND notify,
                            std::string& error)
{
    if (impl_->busy.load()) {
        error = "a download is already active";
        return false;
    }
    if (url.empty()) {
        error = "download URL is empty";
        return false;
    }
    if (impl_->thread.joinable()) {
        impl_->thread.join();
    }
    impl_->pause_requested.store(false);
    impl_->cancel_requested.store(false);
    impl_->notify = notify;
    impl_->thread = std::thread([impl = impl_.get(), url, directory,
                                 expected_sha256]() {
        impl->run(url, directory, expected_sha256);
    });
    return true;
}

void DownloadManager::pause()
{
    impl_->pause_requested.store(true);
}

void DownloadManager::cancel()
{
    impl_->cancel_requested.store(true);
    impl_->pause_requested.store(false);
}

bool DownloadManager::active() const
{
    return impl_->busy.load();
}

std::string DownloadManager::sha256_file(const std::filesystem::path& path,
                                         std::string& error)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = "cannot open file for checksum";
        return {};
    }
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM,
                                    nullptr, 0) != 0) {
        error = "SHA-256 provider unavailable";
        return {};
    }
    DWORD hash_length = 0;
    DWORD result_length = 0;
    if (BCryptGetProperty(algorithm, BCRYPT_HASH_LENGTH,
                          reinterpret_cast<PUCHAR>(&hash_length),
                          sizeof(hash_length), &result_length, 0) != 0 ||
        BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) != 0) {
        BCryptCloseAlgorithmProvider(algorithm, 0);
        error = "cannot initialize SHA-256";
        return {};
    }
    std::vector<char> buffer(1024 * 1024);
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize count = input.gcount();
        if (count > 0) {
            if (BCryptHashData(hash,
                               reinterpret_cast<PUCHAR>(buffer.data()),
                               static_cast<ULONG>(count), 0) != 0) {
                BCryptDestroyHash(hash);
                BCryptCloseAlgorithmProvider(algorithm, 0);
                error = "SHA-256 update failed";
                return {};
            }
        }
    }
    std::vector<unsigned char> digest(hash_length);
    if (BCryptFinishHash(hash, digest.data(), hash_length, 0) != 0) {
        BCryptDestroyHash(hash);
        BCryptCloseAlgorithmProvider(algorithm, 0);
        error = "SHA-256 finalization failed";
        return {};
    }
    BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return hex_lower(digest.data(), digest.size());
}

} // namespace nexus::hub
