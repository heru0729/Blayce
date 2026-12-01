#include "nexus/runtime/gguf.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

using namespace nexus::runtime;

namespace {

std::filesystem::path test_model()
{
    const char* value = std::getenv("NEXUS_TEST_MODEL");
    return value == nullptr ? std::filesystem::path{}
                            : std::filesystem::path(value);
}

} // namespace

TEST(GgufFuzzSmokeTest, TruncatedAndMutatedInputsDoNotCrash)
{
    const auto model = test_model();
    if (model.empty() || !std::filesystem::exists(model)) {
        GTEST_SKIP() << "NEXUS_TEST_MODEL is not set";
    }
    std::ifstream input(model, std::ios::binary);
    ASSERT_TRUE(input);
    const std::vector<char> bytes(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    ASSERT_FALSE(bytes.empty());

    const auto directory =
        std::filesystem::temp_directory_path() / "nexus-gguf-fuzz-smoke";
    std::error_code ec;
    std::filesystem::remove_all(directory, ec);
    std::filesystem::create_directories(directory, ec);
    std::mt19937 rng(0x4E455855U);

    const std::size_t limits[] = {0, 4, 64, 1024,
                                  std::min<std::size_t>(65536, bytes.size())};
    for (const std::size_t limit : limits) {
        const auto path = directory / ("trunc-" + std::to_string(limit) + ".gguf");
        std::ofstream out(path, std::ios::binary);
        out.write(bytes.data(), static_cast<std::streamsize>(limit));
    }
    for (int iteration = 0; iteration < 20; ++iteration) {
        std::vector<char> copy = bytes;
        const int mutations = 1 + static_cast<int>(rng() % 8U);
        for (int i = 0; i < mutations; ++i) {
            const std::size_t position =
                static_cast<std::size_t>(rng() % std::min<std::size_t>(
                    100000, copy.size()));
            copy[position] = static_cast<char>(rng() & 0xFFU);
        }
        const auto path = directory / ("mut-" + std::to_string(iteration) + ".gguf");
        std::ofstream out(path, std::ios::binary);
        out.write(copy.data(), static_cast<std::streamsize>(copy.size()));
    }

    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        try {
            (void)GgufParser::inspect(entry.path());
        } catch (const std::exception&) {
            // Rejection is fine; the process must not crash.
        }
    }
    std::filesystem::remove_all(directory, ec);
}
