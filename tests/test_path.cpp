#include "nexus/runtime/error.h"
#include "nexus/runtime/path.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

using namespace nexus::runtime;

TEST(PathTest, Utf8RoundTripsJapaneseAndSpaces)
{
    const std::string text =
        "C:\\Users\\user\\AppData\\Local\\Temp\\日本語 モデル\\物語 テスト.gguf";
    const std::filesystem::path path = path_from_utf8(text);
    EXPECT_EQ(path_to_utf8(path), text);
    EXPECT_FALSE(path.empty());
    EXPECT_EQ(path.extension().string(), ".gguf");
}

TEST(PathTest, EmptyPathRoundTrips)
{
    EXPECT_TRUE(path_from_utf8("").empty());
    EXPECT_TRUE(path_to_utf8(std::filesystem::path{}).empty());
}

#if defined(_WIN32)
TEST(PathTest, RejectsInvalidUtf8OnWindows)
{
    EXPECT_THROW(path_from_utf8(std::string("\xFF", 1)), Error);
}
#endif
