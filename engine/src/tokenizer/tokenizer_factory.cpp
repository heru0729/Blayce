#include "nexus/runtime/tokenizer.h"

#include "tokenizer_internal.hpp"
#include "nexus/runtime/error.h"

#include <utility>

namespace nexus::runtime {

std::unique_ptr<Tokenizer> create_tokenizer(TokenizerSpec spec)
{
    if (spec.model == "llama") {
        return make_sentencepiece_tokenizer(std::move(spec));
    }
    if (spec.model == "gpt2") {
        return make_gpt2_tokenizer(std::move(spec));
    }
    fail(ErrorCode::unsupported_tokenizer,
         "tokenizer model '" + spec.model +
             "' is not supported (implemented: 'llama' SentencePiece BPE, "
             "'gpt2' byte-level BPE)");
}

std::unique_ptr<Tokenizer> create_tokenizer(const GgufModel& model)
{
    const auto vocabulary = model.vocabulary();
    if (!vocabulary) {
        fail(ErrorCode::unsupported_tokenizer,
             "model does not contain tokenizer.ggml.tokens metadata");
    }

    TokenizerSpec spec;
    spec.model = vocabulary->model;
    spec.pre = vocabulary->pre;
    spec.tokens = vocabulary->tokens;
    spec.scores = vocabulary->scores;
    spec.token_types = vocabulary->token_types;
    spec.merges = vocabulary->merges;
    spec.bos_token_id = vocabulary->bos_token_id;
    spec.eos_token_id = vocabulary->eos_token_id;
    spec.unknown_token_id = vocabulary->unk_token_id;
    spec.padding_token_id = vocabulary->pad_token_id;
    if (vocabulary->add_bos_specified) {
        spec.add_bos = vocabulary->add_bos;
    }
    if (vocabulary->add_eos_specified) {
        spec.add_eos = vocabulary->add_eos;
    }
    if (vocabulary->add_space_prefix_specified) {
        spec.add_space_prefix = vocabulary->add_space_prefix;
    }
    return create_tokenizer(std::move(spec));
}

} // namespace nexus::runtime
