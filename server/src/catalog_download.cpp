#include "catalog_download.hpp"

#include "nexus/runtime/path.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstring>
#include <fstream>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <winhttp.h>
#endif

namespace nexus::server {
namespace {

namespace fs = std::filesystem;

// ---------------------------------------------------------------- SHA-256
// Small self-contained implementation (FIPS 180-4) so download
// verification needs no external dependency on any platform.

class Sha256 {
public:
    Sha256() { reset(); }

    void reset()
    {
        state_ = {0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
                   0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U};
        buffered_ = 0;
        total_ = 0;
    }

    void update(const std::uint8_t* data, std::size_t size)
    {
        total_ += size;
        while (size > 0) {
            const std::size_t take =
                std::min(size, block_.size() - buffered_);
            std::memcpy(block_.data() + buffered_, data, take);
            buffered_ += take;
            data += take;
            size -= take;
            if (buffered_ == block_.size()) {
                transform(block_.data());
                buffered_ = 0;
            }
        }
    }

    std::array<std::uint8_t, 32> finish()
    {
        const std::uint64_t bit_length = total_ * 8;
        const std::uint8_t pad_start = 0x80;
        update_padding(&pad_start, 1);
        const std::uint8_t zero = 0;
        while (buffered_ != 56) {
            update_padding(&zero, 1);
        }
        std::array<std::uint8_t, 8> length{};
        for (int i = 0; i < 8; ++i) {
            length[static_cast<std::size_t>(i)] =
                static_cast<std::uint8_t>(bit_length >> (56 - i * 8));
        }
        update_padding(length.data(), length.size());
        std::array<std::uint8_t, 32> digest{};
        for (std::size_t i = 0; i < state_.size(); ++i) {
            digest[i * 4] = static_cast<std::uint8_t>(state_[i] >> 24);
            digest[i * 4 + 1] = static_cast<std::uint8_t>(state_[i] >> 16);
            digest[i * 4 + 2] = static_cast<std::uint8_t>(state_[i] >> 8);
            digest[i * 4 + 3] = static_cast<std::uint8_t>(state_[i]);
        }
        return digest;
    }

private:
    void update_padding(const std::uint8_t* data, std::size_t size)
    {
        // Like update(), but padding bytes do not count toward total_.
        while (size > 0) {
            const std::size_t take =
                std::min(size, block_.size() - buffered_);
            std::memcpy(block_.data() + buffered_, data, take);
            buffered_ += take;
            data += take;
            size -= take;
            if (buffered_ == block_.size()) {
                transform(block_.data());
                buffered_ = 0;
            }
        }
    }

    static std::uint32_t rotate_right(std::uint32_t value, int bits)
    {
        return (value >> bits) | (value << (32 - bits));
    }

    void transform(const std::uint8_t* block)
    {
        static constexpr std::array<std::uint32_t, 64> kRoundConstants = {
            0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU,
            0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U, 0xd807aa98U, 0x12835b01U,
            0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U,
            0xc19bf174U, 0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
            0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU, 0x983e5152U,
            0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U,
            0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU,
            0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
            0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U,
            0xd6990624U, 0xf40e3585U, 0x106aa070U, 0x19a4c116U, 0x1e376c08U,
            0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU,
            0x682e6ff3U, 0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
            0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U};
        std::array<std::uint32_t, 64> words{};
        for (std::size_t i = 0; i < 16; ++i) {
            words[i] = (static_cast<std::uint32_t>(block[i * 4]) << 24) |
                       (static_cast<std::uint32_t>(block[i * 4 + 1]) << 16) |
                       (static_cast<std::uint32_t>(block[i * 4 + 2]) << 8) |
                       static_cast<std::uint32_t>(block[i * 4 + 3]);
        }
        for (std::size_t i = 16; i < words.size(); ++i) {
            const std::uint32_t s0 = rotate_right(words[i - 15], 7) ^
                                     rotate_right(words[i - 15], 18) ^
                                     (words[i - 15] >> 3);
            const std::uint32_t s1 = rotate_right(words[i - 2], 17) ^
                                     rotate_right(words[i - 2], 19) ^
                                     (words[i - 2] >> 10);
            words[i] = words[i - 16] + s0 + words[i - 7] + s1;
        }
        std::uint32_t a = state_[0];
        std::uint32_t b = state_[1];
        std::uint32_t c = state_[2];
        std::uint32_t d = state_[3];
        std::uint32_t e = state_[4];
        std::uint32_t f = state_[5];
        std::uint32_t g = state_[6];
        std::uint32_t h = state_[7];
        for (std::size_t i = 0; i < words.size(); ++i) {
            const std::uint32_t sum1 = rotate_right(e, 6) ^
                                       rotate_right(e, 11) ^
                                       rotate_right(e, 25);
            const std::uint32_t choose = (e & f) ^ (~e & g);
            const std::uint32_t temp1 =
                h + sum1 + choose + kRoundConstants[i] + words[i];
            const std::uint32_t sum0 = rotate_right(a, 2) ^
                                       rotate_right(a, 13) ^
                                       rotate_right(a, 22);
            const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = sum0 + majority;
            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }
        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
        state_[4] += e;
        state_[5] += f;
        state_[6] += g;
        state_[7] += h;
    }

    std::array<std::uint32_t, 8> state_{};
    std::array<std::uint8_t, 64> block_{};
    std::size_t buffered_ = 0;
    std::uint64_t total_ = 0;
};

std::string to_hex(const std::array<std::uint8_t, 32>& digest)
{
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string result;
    result.reserve(digest.size() * 2);
    for (const std::uint8_t byte : digest) {
        result.push_back(kDigits[byte >> 4]);
        result.push_back(kDigits[byte & 0x0f]);
    }
    return result;
}

std::string lower_ascii(std::string value)
{
    for (char& character : value) {
        character = static_cast<char>(
            std::tolower(static_cast<unsigned char>(character)));
    }
    return value;
}

// ------------------------------------------------------- HTTPS transport

#if defined(_WIN32)

struct WinHttpHandle {
    HINTERNET value = nullptr;
    explicit WinHttpHandle(HINTERNET handle = nullptr) : value(handle) {}
    ~WinHttpHandle()
    {
        if (value != nullptr) {
            WinHttpCloseHandle(value);
        }
    }
    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;
    explicit operator bool() const noexcept { return value != nullptr; }
};

std::wstring widen_utf8(const std::string& text)
{
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
        static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                        static_cast<int>(text.size()), result.data(),
                        length);
    return result;
}

struct ParsedUrl {
    std::string host;
    std::uint16_t port = 443;
    std::string path_and_query = "/";
};

// Catalog URLs are plain https://host/path with no userinfo or fragment.
// Anything else is rejected rather than guessed at.
bool parse_https_url(const std::string& url, ParsedUrl& parsed)
{
    constexpr std::string_view prefix = "https://";
    if (url.rfind(prefix, 0) != 0) {
        return false;
    }
    const std::string rest = url.substr(prefix.size());
    const std::size_t slash = rest.find('/');
    const std::string authority =
        slash == std::string::npos ? rest : rest.substr(0, slash);
    if (authority.empty() ||
        authority.find('@') != std::string::npos ||
        authority.find('#') != std::string::npos) {
        return false;
    }
    parsed.path_and_query =
        slash == std::string::npos ? "/" : rest.substr(slash);
    if (parsed.path_and_query.find('#') != std::string::npos) {
        return false;
    }
    const std::size_t colon = authority.rfind(':');
    if (colon != std::string::npos) {
        parsed.host = authority.substr(0, colon);
        const std::string port_text = authority.substr(colon + 1);
        if (port_text.empty()) {
            return false;
        }
        std::uint32_t port = 0;
        for (const char character : port_text) {
            if (character < '0' || character > '9') {
                return false;
            }
            port = port * 10 + static_cast<std::uint32_t>(character - '0');
            if (port > 65535) {
                return false;
            }
        }
        parsed.port = static_cast<std::uint16_t>(port);
    } else {
        parsed.host = authority;
        parsed.port = 443;
    }
    return !parsed.host.empty();
}

std::string winhttp_error(const char* step)
{
    return std::string(step) + " failed (WinHTTP error " +
           std::to_string(GetLastError()) + ")";
}

// WinHTTP follows redirects by default except https -> http downgrades
// (WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP), which covers
// the Hugging Face resolve URL -> CDN redirect chain. The policy is set
// explicitly so a future default change cannot silently allow a
// downgrade to plaintext.
bool winhttp_fetch(const std::string& url, const fs::path& part_path,
                   const std::atomic<bool>& cancel,
                   const std::function<void(std::uint64_t)>& progress,
                   std::string& error)
{
    ParsedUrl parsed;
    if (!parse_https_url(url, parsed)) {
        error = "unsupported download URL (https required): " + url;
        return false;
    }
    WinHttpHandle session(WinHttpOpen(
        L"NEXUS catalog downloader/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) {
        error = winhttp_error("WinHttpOpen");
        return false;
    }
    // Resolve/connect/send/receive inactivity timeouts. The receive
    // timeout applies between chunks, not to the whole transfer, so a
    // multi-gigabyte download is fine as long as bytes keep arriving.
    WinHttpSetTimeouts(session.value, 30000, 30000, 30000, 120000);
    WinHttpHandle connection(WinHttpConnect(
        session.value, widen_utf8(parsed.host).c_str(), parsed.port, 0));
    if (!connection) {
        error = winhttp_error("WinHttpConnect");
        return false;
    }
    WinHttpHandle request(WinHttpOpenRequest(
        connection.value, L"GET", widen_utf8(parsed.path_and_query).c_str(),
        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE));
    if (!request) {
        error = winhttp_error("WinHttpOpenRequest");
        return false;
    }
    DWORD redirect_policy =
        WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(request.value, WINHTTP_OPTION_REDIRECT_POLICY,
                     &redirect_policy, sizeof(redirect_policy));
    // Resume: a kept .part prefix becomes a Range request. Servers that
    // ignore it answer 200 and the file is restarted below; 206 appends.
    std::uint64_t resume_from = 0;
    {
        std::error_code size_error;
        const std::uintmax_t existing = fs::file_size(part_path, size_error);
        if (!size_error && existing > 0) {
            resume_from = static_cast<std::uint64_t>(existing);
        }
    }
    std::wstring range_header;
    if (resume_from > 0) {
        range_header = L"Range: bytes=" +
                       std::to_wstring(resume_from) + L"-\r\n";
    }
    if (!WinHttpSendRequest(
            request.value,
            range_header.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS
                                 : range_header.c_str(),
            range_header.empty()
                ? 0
                : static_cast<DWORD>(range_header.size()),
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
        error = winhttp_error("WinHttpSendRequest");
        return false;
    }
    if (!WinHttpReceiveResponse(request.value, nullptr)) {
        error = winhttp_error("WinHttpReceiveResponse");
        return false;
    }
    DWORD status_code = 0;
    DWORD status_size = sizeof(status_code);
    if (!WinHttpQueryHeaders(
            request.value,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &status_size,
            WINHTTP_NO_HEADER_INDEX)) {
        error = winhttp_error("WinHttpQueryHeaders");
        return false;
    }
    const bool appending = resume_from > 0 && status_code == 206;
    if (status_code == 416 && resume_from > 0) {
        // Range not satisfiable: the kept prefix is already the whole
        // file (or longer). Let the caller's size/hash check decide.
        if (progress) {
            progress(resume_from);
        }
        return true;
    }
    if (status_code != 200 && !appending) {
        error = "download failed: HTTP " + std::to_string(status_code) +
                " from " + parsed.host;
        return false;
    }

    std::ofstream output(part_path,
                         std::ios::binary |
                             (appending ? std::ios::app : std::ios::trunc));
    if (!output) {
        error = "cannot open download file for writing: " +
                nexus::runtime::path_to_utf8(part_path);
        return false;
    }
    std::vector<char> buffer(256 * 1024);
    std::uint64_t downloaded = appending ? resume_from : 0;
    if (progress && downloaded > 0) {
        progress(downloaded);
    }
    while (true) {
        if (cancel.load()) {
            error = "download cancelled";
            return false;
        }
        DWORD read = 0;
        if (!WinHttpReadData(request.value, buffer.data(),
                             static_cast<DWORD>(buffer.size()), &read)) {
            error = winhttp_error("WinHttpReadData");
            return false;
        }
        if (read == 0) {
            break;
        }
        output.write(buffer.data(), static_cast<std::streamsize>(read));
        if (!output) {
            error = "failed writing download file (disk full?): " +
                    nexus::runtime::path_to_utf8(part_path);
            return false;
        }
        downloaded += read;
        if (progress) {
            progress(downloaded);
        }
    }
    output.flush();
    if (!output) {
        error = "failed writing download file (disk full?): " +
                nexus::runtime::path_to_utf8(part_path);
        return false;
    }
    output.close();
    if (cancel.load()) {
        error = "download cancelled";
        return false;
    }
    return true;
}

#endif // _WIN32

} // namespace

std::string_view to_string(DownloadState state) noexcept
{
    switch (state) {
    case DownloadState::idle: return "idle";
    case DownloadState::downloading: return "downloading";
    case DownloadState::verifying: return "verifying";
    case DownloadState::completed: return "completed";
    case DownloadState::failed: return "failed";
    case DownloadState::cancelled: return "cancelled";
    case DownloadState::already_installed: return "already_installed";
    }
    return "idle";
}

int download_percent(std::uint64_t bytes_downloaded,
                     std::uint64_t total_bytes) noexcept
{
    if (total_bytes == 0) {
        return 0;
    }
    const std::uint64_t percent = bytes_downloaded * 100 / total_bytes;
    return static_cast<int>(std::min<std::uint64_t>(percent, 100));
}

bool download_space_sufficient(std::uint64_t available_bytes,
                               std::uint64_t total_bytes,
                               std::uint64_t existing_part_bytes) noexcept
{
    const std::uint64_t existing =
        std::min(existing_part_bytes, total_bytes);
    const std::uint64_t remaining = total_bytes - existing;
    // Keep some headroom so the volume is not filled to the last byte.
    constexpr std::uint64_t kMarginBytes = 64ULL * 1024 * 1024;
    return available_bytes >= remaining &&
           available_bytes - remaining >=
               std::min(kMarginBytes, remaining);
}

double download_eta_seconds(std::uint64_t bytes_downloaded,
                            std::uint64_t total_bytes,
                            double bytes_per_second) noexcept
{
    if (bytes_downloaded >= total_bytes) {
        return 0.0;
    }
    if (bytes_per_second <= 0.0) {
        return -1.0;
    }
    return static_cast<double>(total_bytes - bytes_downloaded) /
           bytes_per_second;
}

JsonValue download_status_json(const DownloadStatus& status)
{
    JsonValue root = JsonValue::make_object();
    root.object["object"] = JsonValue::make_string("catalog.download");
    root.object["id"] = JsonValue::make_string(status.catalog_id);
    root.object["state"] =
        JsonValue::make_string(std::string(to_string(status.state)));
    root.object["bytes_downloaded"] =
        JsonValue::make_number(static_cast<double>(status.bytes_downloaded));
    root.object["total_bytes"] =
        JsonValue::make_number(static_cast<double>(status.total_bytes));
    root.object["percent"] = JsonValue::make_number(
        status.state == DownloadState::completed ||
                status.state == DownloadState::already_installed
            ? 100
            : download_percent(status.bytes_downloaded,
                               status.total_bytes));
    root.object["file_name"] = JsonValue::make_string(status.file_name);
    root.object["bytes_per_second"] =
        JsonValue::make_number(status.bytes_per_second);
    root.object["eta_seconds"] = JsonValue::make_number(status.eta_seconds);
    root.object["attempt"] =
        JsonValue::make_number(static_cast<double>(status.attempt));
    root.object["resumed_bytes"] =
        JsonValue::make_number(static_cast<double>(status.resumed_bytes));
    root.object["resumable"] = JsonValue::make_bool(status.resumable);
    root.object["installed"] = JsonValue::make_bool(
        status.state == DownloadState::completed ||
        status.state == DownloadState::already_installed);
    if (!status.path.empty()) {
        root.object["path"] = JsonValue::make_string(status.path);
    }
    if (!status.error.empty()) {
        root.object["error"] = JsonValue::make_string(status.error);
    }
    return root;
}

std::string sha256_hex(const void* data, std::size_t size)
{
    Sha256 hash;
    hash.update(static_cast<const std::uint8_t*>(data), size);
    return to_hex(hash.finish());
}

std::string sha256_file_hex(const fs::path& path,
                            const std::atomic<bool>* cancel)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return {};
    }
    Sha256 hash;
    std::array<char, 256 * 1024> buffer{};
    while (input) {
        if (cancel != nullptr && cancel->load()) {
            return {};
        }
        input.read(buffer.data(),
                   static_cast<std::streamsize>(buffer.size()));
        const std::streamsize read = input.gcount();
        if (read > 0) {
            hash.update(reinterpret_cast<const std::uint8_t*>(buffer.data()),
                        static_cast<std::size_t>(read));
        }
    }
    if (input.bad()) {
        return {};
    }
    return to_hex(hash.finish());
}

HttpsFetchFunction default_https_fetch()
{
#if defined(_WIN32)
    return winhttp_fetch;
#else
    return {};
#endif
}

CatalogDownloader::CatalogDownloader(fs::path models_directory,
                                     FetchFunction fetch, Options options)
    : models_directory_(std::move(models_directory))
    , fetch_(std::move(fetch))
    , options_(options)
{
    if (!fetch_) {
        fetch_ = default_https_fetch();
    }
}

CatalogDownloader::~CatalogDownloader()
{
    cancel_.store(true);
    if (thread_.joinable()) {
        thread_.join();
    }
}

bool CatalogDownloader::file_installed(
    const nexus::shared::CatalogModel& model, fs::path& path) const
{
    if (model.file_name.empty()) {
        return false;
    }
    path = models_directory_ /
           nexus::runtime::path_from_utf8(model.file_name);
    std::error_code error_code;
    return fs::is_regular_file(path, error_code);
}

void CatalogDownloader::set_status(const DownloadStatus& status)
{
    std::lock_guard lock(mutex_);
    statuses_[status.catalog_id] = status;
}

CatalogDownloader::StartResult CatalogDownloader::start(
    const nexus::shared::CatalogModel& model)
{
    StartResult result;
    result.status.catalog_id = model.id;
    result.status.file_name = model.file_name;
    result.status.total_bytes = model.file_size_bytes;
    if (model.download_url.empty() || model.file_name.empty() ||
        model.sha256.empty()) {
        result.http_status = 422;
        result.error =
            "catalog entry has no downloadable file: " + model.id;
        result.status.state = DownloadState::failed;
        result.status.error = result.error;
        return result;
    }
    fs::path installed_path;
    if (file_installed(model, installed_path)) {
        result.http_status = 200;
        result.status.state = DownloadState::already_installed;
        result.status.bytes_downloaded = model.file_size_bytes;
        result.status.path = nexus::runtime::path_to_utf8(installed_path);
        set_status(result.status);
        return result;
    }
    if (!supported()) {
        result.http_status = 501;
        result.error =
            "catalog downloads are not supported on this platform "
            "(Windows WinHTTP transport only)";
        result.status.state = DownloadState::failed;
        result.status.error = result.error;
        return result;
    }
    {
        std::lock_guard lock(mutex_);
        if (!active_id_.empty()) {
            if (active_id_ == model.id) {
                result.http_status = 202;
                result.status = statuses_[model.id];
                return result;
            }
            result.http_status = 409;
            result.error =
                "another catalog download is in progress: " + active_id_;
            result.status.state = DownloadState::idle;
            result.status.error = result.error;
            return result;
        }
    }
    if (thread_.joinable()) {
        thread_.join();
    }
    std::error_code error_code;
    fs::create_directories(models_directory_, error_code);
    if (error_code) {
        result.http_status = 500;
        result.error = "cannot create models directory: " +
                       error_code.message();
        result.status.state = DownloadState::failed;
        result.status.error = result.error;
        return result;
    }
    {
        // Disk-space precheck: fail before transferring gigabytes that
        // cannot land. A kept .part prefix only needs the remainder.
        const fs::path part_path =
            fs::path((models_directory_ /
                      nexus::runtime::path_from_utf8(model.file_name))
                         .string() +
                     ".part");
        std::error_code size_error;
        const std::uintmax_t existing = fs::file_size(part_path, size_error);
        const std::uint64_t existing_part =
            size_error ? 0 : static_cast<std::uint64_t>(existing);
        result.status.resumed_bytes =
            std::min(existing_part, model.file_size_bytes);
        result.status.bytes_downloaded = result.status.resumed_bytes;
        result.status.resumable = existing_part > 0 &&
                                  existing_part < model.file_size_bytes;
        const fs::space_info space = fs::space(models_directory_, error_code);
        if (!error_code &&
            !download_space_sufficient(
                static_cast<std::uint64_t>(space.available),
                model.file_size_bytes, existing_part)) {
            result.http_status = 507;
            result.error =
                "not enough free disk space for " + model.file_name +
                ": need " +
                std::to_string(model.file_size_bytes -
                               result.status.resumed_bytes) +
                " more bytes, " +
                std::to_string(static_cast<std::uint64_t>(space.available)) +
                " available on the models volume";
            result.status.state = DownloadState::failed;
            result.status.error = result.error;
            return result;
        }
    }
    {
        std::lock_guard lock(mutex_);
        // Re-check under the lock: a concurrent start may have won while
        // the previous thread was being joined above.
        if (!active_id_.empty()) {
            result.http_status = active_id_ == model.id ? 202 : 409;
            if (active_id_ == model.id) {
                result.status = statuses_[model.id];
            } else {
                result.error =
                    "another catalog download is in progress: " + active_id_;
                result.status.error = result.error;
            }
            return result;
        }
        active_id_ = model.id;
        cancel_.store(false);
        result.status.state = DownloadState::downloading;
        statuses_[model.id] = result.status;
    }
    result.http_status = 202;
    thread_ = std::thread([this, model] { run(model); });
    return result;
}

DownloadStatus CatalogDownloader::status(
    const nexus::shared::CatalogModel& model) const
{
    {
        std::lock_guard lock(mutex_);
        const auto found = statuses_.find(model.id);
        if (found != statuses_.end()) {
            // A recorded completed/already-installed entry can go stale
            // if the file was removed outside the server; only then does
            // the file check below override the recorded state.
            if (found->second.state != DownloadState::completed &&
                found->second.state != DownloadState::already_installed) {
                return found->second;
            }
            fs::path installed_path;
            if (file_installed(model, installed_path)) {
                return found->second;
            }
        }
    }
    DownloadStatus status;
    status.catalog_id = model.id;
    status.file_name = model.file_name;
    status.total_bytes = model.file_size_bytes;
    fs::path installed_path;
    if (file_installed(model, installed_path)) {
        status.state = DownloadState::already_installed;
        status.bytes_downloaded = model.file_size_bytes;
        status.path = nexus::runtime::path_to_utf8(installed_path);
    }
    return status;
}

std::map<std::string, DownloadStatus> CatalogDownloader::snapshot() const
{
    std::lock_guard lock(mutex_);
    return statuses_;
}

bool CatalogDownloader::cancel(const std::string& catalog_id)
{
    std::lock_guard lock(mutex_);
    if (active_id_ != catalog_id) {
        return false;
    }
    cancel_.store(true);
    return true;
}

void CatalogDownloader::run(nexus::shared::CatalogModel model)
{
    DownloadStatus status;
    status.catalog_id = model.id;
    status.file_name = model.file_name;
    status.total_bytes = model.file_size_bytes;
    status.state = DownloadState::downloading;

    const fs::path final_path =
        models_directory_ / nexus::runtime::path_from_utf8(model.file_name);
    const fs::path part_path = fs::path(final_path.string() + ".part");

    const auto finish = [this](DownloadStatus final_status) {
        final_status.bytes_per_second = 0.0;
        if (final_status.state == DownloadState::completed ||
            final_status.state == DownloadState::already_installed) {
            final_status.eta_seconds = 0.0;
            final_status.resumable = false;
        } else {
            final_status.eta_seconds = -1.0;
        }
        {
            std::lock_guard lock(mutex_);
            statuses_[final_status.catalog_id] = final_status;
            if (active_id_ == final_status.catalog_id) {
                active_id_.clear();
            }
        }
    };
    const auto remove_part = [&part_path] {
        std::error_code error_code;
        fs::remove(part_path, error_code);
    };
    const auto part_size = [&part_path]() -> std::uint64_t {
        std::error_code error_code;
        const std::uintmax_t size = fs::file_size(part_path, error_code);
        return error_code ? 0 : static_cast<std::uint64_t>(size);
    };
    // A kept prefix only helps when it is a strict prefix of the file.
    const auto refresh_resumable = [&] {
        const std::uint64_t size = part_size();
        status.resumable = size > 0 && size < model.file_size_bytes;
        if (status.bytes_downloaded < size &&
            size <= model.file_size_bytes) {
            status.bytes_downloaded = size;
        }
    };

    if (part_size() > model.file_size_bytes) {
        // Longer than the catalog file: cannot be a valid prefix.
        remove_part();
    }
    status.resumed_bytes = part_size();
    status.bytes_downloaded = status.resumed_bytes;
    refresh_resumable();
    set_status(status);

    // Speed sampling for the GUI: exponential smoothing over progress
    // callbacks, reset per attempt so a resume does not spike.
    auto sample_time = std::chrono::steady_clock::now();
    std::uint64_t sample_bytes = status.bytes_downloaded;
    const auto on_progress = [&](std::uint64_t downloaded) {
        status.bytes_downloaded = downloaded;
        const auto now = std::chrono::steady_clock::now();
        const double elapsed =
            std::chrono::duration<double>(now - sample_time).count();
        if (elapsed >= 0.25 && downloaded >= sample_bytes) {
            const double instant =
                static_cast<double>(downloaded - sample_bytes) / elapsed;
            status.bytes_per_second =
                status.bytes_per_second <= 0.0
                    ? instant
                    : status.bytes_per_second * 0.7 + instant * 0.3;
            sample_time = now;
            sample_bytes = downloaded;
        } else if (downloaded < sample_bytes) {
            // Transport restarted from zero; drop the stale sample.
            sample_time = now;
            sample_bytes = downloaded;
            status.bytes_per_second = 0.0;
        }
        status.eta_seconds = download_eta_seconds(
            status.bytes_downloaded, status.total_bytes,
            status.bytes_per_second);
        set_status(status);
    };

    const int max_attempts = std::max(1, options_.max_attempts);
    std::string error;
    bool fetched = part_size() == model.file_size_bytes &&
                   model.file_size_bytes > 0;
    for (int attempt = 1; !fetched && attempt <= max_attempts; ++attempt) {
        status.attempt = attempt;
        status.state = DownloadState::downloading;
        status.error.clear();
        sample_time = std::chrono::steady_clock::now();
        sample_bytes = part_size();
        status.bytes_downloaded = sample_bytes;
        status.bytes_per_second = 0.0;
        status.eta_seconds = -1.0;
        refresh_resumable();
        set_status(status);

        error.clear();
        fetched = fetch_(model.download_url, part_path, cancel_,
                         on_progress, error);
        if (cancel_.load()) {
            break;
        }
        if (fetched && part_size() < model.file_size_bytes) {
            // Transport reported success but the file is short
            // (truncated transfer): resume it like a failure.
            fetched = false;
            error = "download truncated: got " +
                    std::to_string(part_size()) + " of " +
                    std::to_string(model.file_size_bytes) + " bytes";
        }
        if (fetched || attempt == max_attempts) {
            break;
        }
        // Client errors (except timeout/rate-limit) will not heal by
        // retrying; everything else gets another attempt from the
        // kept .part prefix.
        const bool http_client_error =
            error.rfind("download failed: HTTP 4", 0) == 0 &&
            error.find("HTTP 408") == std::string::npos &&
            error.find("HTTP 429") == std::string::npos;
        if (http_client_error) {
            break;
        }
        status.error = error.empty() ? "download failed" : error;
        refresh_resumable();
        set_status(status);
        const int delay_ms = options_.retry_delay_ms * attempt;
        for (int waited = 0; waited < delay_ms && !cancel_.load();
             waited += 50) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
    if (!fetched) {
        refresh_resumable();
        status.state = cancel_.load() ? DownloadState::cancelled
                                      : DownloadState::failed;
        status.error = error.empty() ? "download failed" : error;
        if (status.resumable) {
            status.error +=
                " (partial download kept; starting again resumes it)";
        }
        finish(status);
        return;
    }

    status.state = DownloadState::verifying;
    status.bytes_downloaded = model.file_size_bytes;
    status.bytes_per_second = 0.0;
    status.eta_seconds = -1.0;
    set_status(status);

    std::error_code error_code;
    const std::uintmax_t downloaded_size = fs::file_size(part_path, error_code);
    if (error_code || downloaded_size != model.file_size_bytes) {
        remove_part();
        status.resumable = false;
        status.state = DownloadState::failed;
        status.error = "downloaded size mismatch: got " +
                       std::to_string(error_code ? 0 : downloaded_size) +
                       " bytes, expected " +
                       std::to_string(model.file_size_bytes);
        finish(status);
        return;
    }
    const std::string digest = sha256_file_hex(part_path, &cancel_);
    if (cancel_.load()) {
        // The complete file stays as .part; the next start verifies it
        // without re-downloading.
        status.resumable = false;
        status.state = DownloadState::cancelled;
        status.error = "download cancelled";
        finish(status);
        return;
    }
    if (digest.empty() || lower_ascii(digest) != lower_ascii(model.sha256)) {
        remove_part();
        status.resumable = false;
        status.state = DownloadState::failed;
        status.error =
            "SHA-256 verification failed; the downloaded file was deleted";
        finish(status);
        return;
    }

    if (fs::is_regular_file(final_path, error_code)) {
        // Appeared while downloading (e.g. placed manually). Never
        // overwrite an existing model file.
        remove_part();
        status.state = DownloadState::already_installed;
        status.path = nexus::runtime::path_to_utf8(final_path);
        finish(status);
        return;
    }
    fs::rename(part_path, final_path, error_code);
    if (error_code) {
        // Keep the verified .part file so it can be renamed manually.
        status.state = DownloadState::failed;
        status.error = "download verified but rename failed: " +
                       error_code.message() + " (verified file kept at " +
                       nexus::runtime::path_to_utf8(part_path) + ")";
        finish(status);
        return;
    }
    status.state = DownloadState::completed;
    status.bytes_downloaded = model.file_size_bytes;
    status.path = nexus::runtime::path_to_utf8(final_path);
    finish(status);
}

} // namespace nexus::server
