#pragma once

#include <cstdint>

#include "wasm_symbol.h"

// The most bytes one file_download_chunk returns: its reply, with the Candid
// around the chunk, stays below the IC's 2 MiB limit on a reply
constexpr std::uint64_t MAX_DOWNLOAD_CHUNKSIZE = 2000000;

void file_download_chunk()
    WASM_SYMBOL_EXPORTED("canister_query file_download_chunk");
