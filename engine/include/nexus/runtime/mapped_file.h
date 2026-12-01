#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>

namespace nexus::runtime {

// Read-only memory mapping. Model weights are never copied during inspection
// or tensor access; Linux/macOS use mmap, Windows uses CreateFileMapping.
class MappedFile {
public:
    static std::shared_ptr<MappedFile> open(const std::filesystem::path& path);

    ~MappedFile();

    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    const std::uint8_t* data() const noexcept;
    std::size_t size() const noexcept;
    const std::filesystem::path& path() const noexcept;

private:
    MappedFile();

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace nexus::runtime
