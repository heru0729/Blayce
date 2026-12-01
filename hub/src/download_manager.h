#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include <windows.h>

namespace nexus::hub {

class DownloadManager {
public:
    DownloadManager();
    ~DownloadManager();

    DownloadManager(const DownloadManager&) = delete;
    DownloadManager& operator=(const DownloadManager&) = delete;

    // Starts a direct HTTP(S) file download. The final filename is derived from
    // the URL. Existing ".part" data is resumed when the server supports
    // Range. Progress and completion are posted to `notify` using
    // WM_APP_DOWNLOAD_PROGRESS / WM_APP_DOWNLOAD_DONE.
    bool start(const std::string& url, const std::filesystem::path& directory,
               const std::string& expected_sha256, HWND notify,
               std::string& error);

    void pause();
    void cancel();
    bool active() const;

    static std::string sha256_file(const std::filesystem::path& path,
                                   std::string& error);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::hub
