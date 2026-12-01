#include "nexus/runtime/mapped_file.h"

#include "nexus/runtime/error.h"

#include <limits>
#include <string>

#if defined(_WIN32)
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace nexus::runtime {
namespace {

#if defined(_WIN32)
std::string win32_error_message(DWORD code)
{
    LPSTR buffer = nullptr;
    const DWORD length = FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPSTR>(&buffer), 0, nullptr);
    std::string message;
    if (length != 0 && buffer != nullptr) {
        message.assign(buffer, length);
        while (!message.empty() &&
               (message.back() == '\r' || message.back() == '\n' || message.back() == ' ')) {
            message.pop_back();
        }
    } else {
        message = "Win32 error " + std::to_string(code);
    }
    if (buffer != nullptr) {
        LocalFree(buffer);
    }
    return message;
}
#endif

} // namespace

struct MappedFile::Impl {
    std::filesystem::path path;
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;

#if defined(_WIN32)
    HANDLE file = INVALID_HANDLE_VALUE;
    HANDLE mapping = nullptr;
#else
    int fd = -1;
#endif

    ~Impl()
    {
#if defined(_WIN32)
        if (data != nullptr) {
            UnmapViewOfFile(data);
        }
        if (mapping != nullptr) {
            CloseHandle(mapping);
        }
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
#else
        if (data != nullptr) {
            munmap(const_cast<std::uint8_t*>(data), size);
        }
        if (fd >= 0) {
            close(fd);
        }
#endif
    }
};

MappedFile::MappedFile() = default;

MappedFile::~MappedFile() = default;

std::shared_ptr<MappedFile> MappedFile::open(const std::filesystem::path& path)
{
    auto result = std::shared_ptr<MappedFile>(new MappedFile());
    auto impl = std::make_unique<Impl>();
    impl->path = path;

#if defined(_WIN32)
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        fail(ErrorCode::io_error, "cannot open '" + path.string() + "': " +
                                      win32_error_message(GetLastError()));
    }
    impl->file = file;

    LARGE_INTEGER file_size{};
    if (!GetFileSizeEx(file, &file_size)) {
        fail(ErrorCode::io_error, "cannot query size of '" + path.string() + "': " +
                                      win32_error_message(GetLastError()));
    }
    if (file_size.QuadPart <= 0) {
        fail(ErrorCode::malformed_file, "file is empty: '" + path.string() + "'");
    }
    if (static_cast<unsigned long long>(file_size.QuadPart) >
        static_cast<unsigned long long>(std::numeric_limits<std::size_t>::max())) {
        fail(ErrorCode::out_of_range, "file too large to map: '" + path.string() + "'");
    }
    impl->size = static_cast<std::size_t>(file_size.QuadPart);

    const HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (mapping == nullptr) {
        fail(ErrorCode::io_error, "cannot create mapping for '" + path.string() + "': " +
                                      win32_error_message(GetLastError()));
    }
    impl->mapping = mapping;

    const void* view = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    if (view == nullptr) {
        fail(ErrorCode::io_error, "cannot map '" + path.string() + "': " +
                                      win32_error_message(GetLastError()));
    }
    impl->data = static_cast<const std::uint8_t*>(view);
#else
    const int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        fail(ErrorCode::io_error,
             "cannot open '" + path.string() + "': " + std::strerror(errno));
    }
    impl->fd = fd;

    struct stat status{};
    if (fstat(fd, &status) != 0) {
        fail(ErrorCode::io_error,
             "cannot query size of '" + path.string() + "': " + std::strerror(errno));
    }
    if (status.st_size <= 0) {
        fail(ErrorCode::malformed_file, "file is empty: '" + path.string() + "'");
    }
    impl->size = static_cast<std::size_t>(status.st_size);

    void* view = mmap(nullptr, impl->size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (view == MAP_FAILED) {
        fail(ErrorCode::io_error,
             "cannot map '" + path.string() + "': " + std::strerror(errno));
    }
    impl->data = static_cast<const std::uint8_t*>(view);
#endif

    result->impl_ = std::move(impl);
    return result;
}

const std::uint8_t* MappedFile::data() const noexcept
{
    return impl_ ? impl_->data : nullptr;
}

std::size_t MappedFile::size() const noexcept
{
    return impl_ ? impl_->size : 0;
}

const std::filesystem::path& MappedFile::path() const noexcept
{
    static const std::filesystem::path empty;
    return impl_ ? impl_->path : empty;
}

} // namespace nexus::runtime
