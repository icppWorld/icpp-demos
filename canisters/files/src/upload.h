#pragma once

#include <cstdint>

#include "wasm_symbol.h"

// A chunk may not end past this size: 4 GiB, a bound for this demo. The
// files live in stable memory, and a write far past the end of a file fills
// the gap with zeros, so an offset without a bound would let one call grow
// the canister's stable memory, and what it pays for storage, without limit
constexpr std::uint64_t MAX_UPLOAD_FILESIZE = 4ULL * 1024 * 1024 * 1024;

void file_upload_chunk()
    WASM_SYMBOL_EXPORTED("canister_update file_upload_chunk");
