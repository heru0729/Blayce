#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nexus::shared {

// A reference entry for a real, published GGUF repository, including the
// exact file the catalog downloader fetches (download_url / file_size_bytes
// / sha256). "local" status is decided separately by the caller. Runtime
// and Japanese quality are never implied just because a repository exists
// or because its file can be downloaded.
struct CatalogModel {
    std::string id;
    std::string name;
    std::string developer;
    std::string family;
    double parameters_billion = 0.0;
    std::string quantization;
    std::uint64_t file_size_bytes = 0;
    std::uint32_t context_length = 0;
    std::string license;
    std::string source_url;
    // "GGUF reference; NEXUS load/runtime verification not performed here"
    std::string runtime_status;
    std::string japanese_status;
    // True only when the Runtime architecture registry can execute this family.
    bool runtime_supported = false;
    std::string file_name;
    std::string download_url;
    std::string sha256;
};

const std::vector<CatalogModel>& builtin_catalog();

// Case-insensitive ASCII match against id, name, developer, family, license,
// and quantization. Empty query returns every entry.
std::vector<const CatalogModel*> search_catalog(std::string_view query);

// False positives are possible (a family token in a local filename). The
// caller should label this as a possible local match, not an identity check.
bool catalog_matches_local_name(const CatalogModel& model,
                                std::string_view local_name);

// Case-insensitive ASCII search over id/name/developer/family/license/quant.
bool catalog_matches_query(const CatalogModel& model, std::string_view query);

enum class CatalogFit {
    fits_ram,
    offload_or_gpu,
    too_large,
    unknown,
};

std::string_view to_string(CatalogFit fit) noexcept;

// Estimated only: file size plus a 1 GiB runtime/workspace allowance. It is a
// recommendation, not a guarantee that a model will load or run fast.
CatalogFit estimate_fit(const CatalogModel& model, std::uint64_t ram_bytes,
                        std::uint64_t vram_bytes);

} // namespace nexus::shared
