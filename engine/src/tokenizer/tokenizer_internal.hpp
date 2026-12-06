#pragma once

#include "nexus/runtime/tokenizer.h"

#include <memory>

namespace nexus::runtime {

std::unique_ptr<Tokenizer> make_sentencepiece_tokenizer(TokenizerSpec spec);
std::unique_ptr<Tokenizer> make_gpt2_tokenizer(TokenizerSpec spec);

} // namespace nexus::runtime
