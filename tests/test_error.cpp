#include "nexus/runtime/error.h"

#include <gtest/gtest.h>

#include <string>

using namespace nexus::runtime;

TEST(ErrorTest, CodeIsPreserved)
{
    const Error error(ErrorCode::io_error, "cannot open file");
    EXPECT_EQ(error.code(), ErrorCode::io_error);
    const std::string message = error.what();
    EXPECT_NE(message.find("io_error"), std::string::npos);
    EXPECT_NE(message.find("cannot open file"), std::string::npos);
}

TEST(ErrorTest, FailThrowsTypedError)
{
    try {
        fail(ErrorCode::shape_mismatch, "bad shape");
        FAIL() << "fail() did not throw";
    } catch (const Error& error) {
        EXPECT_EQ(error.code(), ErrorCode::shape_mismatch);
        EXPECT_NE(std::string(error.what()).find("bad shape"), std::string::npos);
    }
}

TEST(ErrorTest, AllCodesHaveStableNames)
{
    const ErrorCode codes[] = {
        ErrorCode::invalid_argument,
        ErrorCode::out_of_range,
        ErrorCode::io_error,
        ErrorCode::malformed_file,
        ErrorCode::unsupported_version,
        ErrorCode::unsupported_dtype,
        ErrorCode::unsupported_quantization,
        ErrorCode::unsupported_architecture,
        ErrorCode::unsupported_tokenizer,
        ErrorCode::shape_mismatch,
        ErrorCode::out_of_memory,
        ErrorCode::backend_unavailable,
        ErrorCode::invalid_state,
        ErrorCode::cancelled,
        ErrorCode::internal,
    };
    for (const auto code : codes) {
        EXPECT_FALSE(to_string(code).empty());
        EXPECT_NE(to_string(code), "unknown");
    }
}
