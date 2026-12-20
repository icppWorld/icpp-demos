// Main entry point for a native debug executable.
// Build it with: `icpp build-native` from the parent folder where 'icpp.toml' resides

#include "main.h"

#include <cstdio>
#include <filesystem>
#include <iostream>

#include "../src/download.h"
#include "../src/io.h"
#include "../src/upgrade_hooks.h"
#include "../src/upload.h"

// The Mock IC
#include "mock_ic.h"

int main() {
  MockIC mockIC(true);

  // -----------------------------------------------------------------------------
  // Configs for the tests:

  // The pretend principals of the caller
  std::string my_principal{
      "expmt-gtxsw-inftj-ttabj-qhp5s-nozup-n3bbo-k7zvn-dg4he-knac3-lae"};
  std::string anonymous_principal{"2vxsx-fae"};

  bool silent_on_trap = true;

  // -----------------------------------------------------------------------------
  // '()' -> '(variant { Ok = record { data = vec { "Hello "; "from the "; "internal data file!";}; header = "_data_";} })'
  mockIC.run_test(
      "write_read_during_query", write_read_during_query, "4449444c0000",
      "4449444c036b01bc8a01016c02aaac8d9304028d9380e80f716d71010000030648656c6c6f200966726f6d207468652013696e7465726e616c20646174612066696c6521065f646174615f",
      silent_on_trap, my_principal);

  // '()' -> '(variant { Ok = record { data = vec { "Hello "; "from the "; "internal data file!";}; header = "_data_";} })'
  mockIC.run_test(
      "write_read_during_update", write_read_during_update, "4449444c0000",
      "4449444c036b01bc8a01016c02aaac8d9304028d9380e80f716d71010000030648656c6c6f200966726f6d207468652013696e7465726e616c20646174612066696c6521065f646174615f",
      silent_on_trap, my_principal);

  // download the file with ~1.9Mb chunk (1.9x1024x1024 bytes)
  // '(record { filename="internal_data_file"; chunksize=2000000 : nat64; offset=0 : nat64 })' ->
  // '(variant { Err = variant { Other = "file_download_chunk: ERROR: failed to open ifstream for file internal_data_file" } })'
  mockIC.run_test(
      "file_download_chunk", file_download_chunk,
      "4449444c016c0393affe810678c7dda8bb0771aec3faa40b780100000000000000000012696e7465726e616c5f646174615f66696c6580841e0000000000",
      "4449444c036b01bc8a01016c0582e1b793047eed8c8bae040293affe810678bdbaf9d50778aec3faa40b786d7b01000001405f646174615f060000000000000048656c6c6f20090000000000000066726f6d20746865201300000000000000696e7465726e616c20646174612066696c6521000000000000000040000000000000004000000000000000",
      silent_on_trap, my_principal);

  // A caller that is not a controller can't upload: it would write into the
  // canister's memory. A valid argument, so only the controller check traps:
  // '(record { filename = "x"; chunk = vec {}; chunksize = 0 : nat64; offset = 0 : nat64 })' -> trap
  mockIC.run_trap_test(
      "file_upload_chunk not controller", file_upload_chunk,
      "4449444c026c04ed8c8bae040193affe810678c7dda8bb0771aec3faa40b786d7b010000000000000000000001780000000000000000",
      silent_on_trap, anonymous_principal);

  // An upload in two chunks keeps both: the second chunk is written after the
  // first, without emptying the file. A run that stopped early may have left
  // the folder of the failed-rewrite test below.
  std::remove("two_chunks.bin");
  std::error_code ec;
  std::filesystem::remove_all(".file_upload_chunk.tmp", ec);

  // A first chunk at an offset creates the file.
  // '(record { filename = "two_chunks.bin"; chunk = blob "def"; chunksize = 3 : nat64; offset = 3 : nat64 })' ->
  // '(variant { Ok = record { filesize = 6 : nat64 } })'
  mockIC.run_test(
      "file_upload_chunk two_chunks.bin missing file", file_upload_chunk,
      "4449444c026c04ed8c8bae040193affe810678c7dda8bb0771aec3faa40b786d7b01000364656603000000000000000e74776f5f6368756e6b732e62696e0300000000000000",
      "4449444c026b01bc8a01016c01bdbaf9d507780100000600000000000000",
      silent_on_trap, my_principal);

  // '(record { filename = "two_chunks.bin"; chunksize = 6 : nat64; offset = 0 : nat64 })' ->
  // '(variant { Ok = record { done = true; chunk = blob "\00\00\00def"; chunksize = 6 : nat64; filesize = 6 : nat64; offset = 0 : nat64 } })'
  mockIC.run_test(
      "file_download_chunk two_chunks.bin missing file", file_download_chunk,
      "4449444c016c0393affe810678c7dda8bb0771aec3faa40b78010000000000000000000e74776f5f6368756e6b732e62696e0600000000000000",
      "4449444c036b01bc8a01016c0582e1b793047eed8c8bae040293affe810678bdbaf9d50778aec3faa40b786d7b0100000106000000646566000000000000000006000000000000000600000000000000",
      silent_on_trap, my_principal);

  // '(record { filename = "two_chunks.bin"; chunk = blob "abc"; chunksize = 3 : nat64; offset = 0 : nat64 })' ->
  // '(variant { Ok = record { filesize = 3 : nat64 } })'
  mockIC.run_test(
      "file_upload_chunk two_chunks.bin 1/2", file_upload_chunk,
      "4449444c026c04ed8c8bae040193affe810678c7dda8bb0771aec3faa40b786d7b01000361626300000000000000000e74776f5f6368756e6b732e62696e0300000000000000",
      "4449444c026b01bc8a01016c01bdbaf9d507780100000300000000000000",
      silent_on_trap, my_principal);

  // '(record { filename = "two_chunks.bin"; chunk = blob "def"; chunksize = 3 : nat64; offset = 3 : nat64 })' ->
  // '(variant { Ok = record { filesize = 6 : nat64 } })'
  mockIC.run_test(
      "file_upload_chunk two_chunks.bin 2/2", file_upload_chunk,
      "4449444c026c04ed8c8bae040193affe810678c7dda8bb0771aec3faa40b786d7b01000364656603000000000000000e74776f5f6368756e6b732e62696e0300000000000000",
      "4449444c026b01bc8a01016c01bdbaf9d507780100000600000000000000",
      silent_on_trap, my_principal);

  // '(record { filename = "two_chunks.bin"; chunksize = 6 : nat64; offset = 0 : nat64 })' ->
  // '(variant { Ok = record { done = true; chunk = blob "abcdef"; chunksize = 6 : nat64; filesize = 6 : nat64; offset = 0 : nat64 } })'
  mockIC.run_test(
      "file_download_chunk two_chunks.bin", file_download_chunk,
      "4449444c016c0393affe810678c7dda8bb0771aec3faa40b78010000000000000000000e74776f5f6368756e6b732e62696e0600000000000000",
      "4449444c036b01bc8a01016c0582e1b793047eed8c8bae040293affe810678bdbaf9d50778aec3faa40b786d7b0100000106616263646566000000000000000006000000000000000600000000000000",
      silent_on_trap, my_principal);

  // A huge chunksize is clamped to the bytes left in the file: no trap.
  // 18446744073709551615 is the largest nat64.
  std::string did = "src/files.did";
  mockIC.run_test_text("file_download_chunk huge chunksize",
                       file_download_chunk, did, "file_download_chunk",
                       "(record { filename = \"two_chunks.bin\"; chunksize = "
                       "18446744073709551615 : nat64; offset = 0 : nat64 })",
                       "chunk = blob \"abcdef\"", silent_on_trap,
                       anonymous_principal);
  mockIC.run_test_text(
      "file_download_chunk huge chunksize, done", file_download_chunk, did,
      "file_download_chunk",
      "(record { filename = \"two_chunks.bin\"; chunksize = "
      "18446744073709551615 : nat64; offset = 2 : nat64 })",
      "done = true; chunk = blob \"cdef\"; offset = 2 : nat64; "
      "filesize = 6 : nat64; chunksize = 4 : nat64;",
      silent_on_trap, anonymous_principal);

  // An offset past the end of the file returns no bytes
  mockIC.run_test_text(
      "file_download_chunk offset past the end", file_download_chunk, did,
      "file_download_chunk",
      "(record { filename = \"two_chunks.bin\"; chunksize = 10 : nat64; "
      "offset = 18446744073709551615 : nat64 })",
      "chunk = blob \"\"", silent_on_trap, anonymous_principal);

  // A chunksize that is not the length of the chunk is refused, and the file
  // is left as it was
  mockIC.run_test_text(
      "file_upload_chunk chunksize mismatch", file_upload_chunk, did,
      "file_upload_chunk",
      "(record { filename = \"two_chunks.bin\"; chunk = blob \"xyz\"; "
      "chunksize = 4 : nat64; offset = 0 : nat64 })",
      "is not the length of the chunk", silent_on_trap, my_principal);

  // A chunk that would end past the largest file size is refused
  mockIC.run_test_text(
      "file_upload_chunk offset too large", file_upload_chunk, did,
      "file_upload_chunk",
      "(record { filename = \"two_chunks.bin\"; chunk = blob \"xyz\"; "
      "chunksize = 3 : nat64; offset = 4294967294 : nat64 })",
      "past the largest file size", silent_on_trap, my_principal);

  // A rewrite at offset 0 that fails keeps the existing file: a folder in
  // the way of the temporary file makes it fail
  if (!std::filesystem::create_directory(".file_upload_chunk.tmp")) {
    std::cout << "ERROR: could not create .file_upload_chunk.tmp" << std::endl;
    std::remove("two_chunks.bin");
    return 1;
  }
  mockIC.run_test_text(
      "file_upload_chunk failed rewrite", file_upload_chunk, did,
      "file_upload_chunk",
      "(record { filename = \"two_chunks.bin\"; chunk = blob \"xyz\"; "
      "chunksize = 3 : nat64; offset = 0 : nat64 })",
      "failed to open ofstream for file two_chunks.bin", silent_on_trap,
      my_principal);
  std::filesystem::remove(".file_upload_chunk.tmp", ec);
  mockIC.run_test_text(
      "file_download_chunk after refused uploads", file_download_chunk, did,
      "file_download_chunk",
      "(record { filename = \"two_chunks.bin\"; chunksize = 6 : nat64; "
      "offset = 0 : nat64 })",
      "chunk = blob \"abcdef\"", silent_on_trap, my_principal);

  // The name of the temporary file is refused
  mockIC.run_test_text(
      "file_upload_chunk temporary name", file_upload_chunk, did,
      "file_upload_chunk",
      "(record { filename = \".file_upload_chunk.tmp\"; chunk = blob "
      "\"xyz\"; chunksize = 3 : nat64; offset = 0 : nat64 })",
      "is reserved", silent_on_trap, my_principal);
  // A NUL in a filename is refused: the filesystem would see the name before it
  mockIC.run_test_text(
      "file_upload_chunk NUL in the filename", file_upload_chunk, did,
      "file_upload_chunk",
      "(record { filename = \".file_upload_chunk.tmp\\00x\"; chunk = blob "
      "\"xyz\"; chunksize = 3 : nat64; offset = 0 : nat64 })",
      "may not contain a NUL character", silent_on_trap, my_principal);
  mockIC.run_test_text(
      "file_upload_chunk temporary name in capitals", file_upload_chunk, did,
      "file_upload_chunk",
      "(record { filename = \".FILE_UPLOAD_CHUNK.TMP\"; chunk = blob "
      "\"xyz\"; chunksize = 3 : nat64; offset = 0 : nat64 })",
      "is reserved", silent_on_trap, my_principal);
  mockIC.run_test_text(
      "file_upload_chunk temporary name in a folder", file_upload_chunk, did,
      "file_upload_chunk",
      "(record { filename = \"./.file_upload_chunk.tmp\"; chunk = blob "
      "\"xyz\"; chunksize = 3 : nat64; offset = 0 : nat64 })",
      "is reserved", silent_on_trap, my_principal);

  // A chunksize of 0 before the end of the file is refused: a client would
  // never be done
  mockIC.run_test_text(
      "file_download_chunk chunksize 0", file_download_chunk, did,
      "file_download_chunk",
      "(record { filename = \"two_chunks.bin\"; chunksize = 0 : nat64; "
      "offset = 0 : nat64 })",
      "ERROR: chunksize is 0", silent_on_trap, my_principal);

  // A first chunk into a folder that does not exist fails, and says so
  mockIC.run_test_text(
      "file_upload_chunk missing folder", file_upload_chunk, did,
      "file_upload_chunk",
      "(record { filename = \"no_such_folder/a.bin\"; chunk = blob \"xyz\"; "
      "chunksize = 3 : nat64; offset = 0 : nat64 })",
      "failed to open ofstream for file no_such_folder/a.bin", silent_on_trap,
      my_principal);

  // A rewrite at offset 0 replaces the existing file
  mockIC.run_test_text(
      "file_upload_chunk rewrite", file_upload_chunk, did, "file_upload_chunk",
      "(record { filename = \"two_chunks.bin\"; chunk = blob \"xy\"; "
      "chunksize = 2 : nat64; offset = 0 : nat64 })",
      "filesize = 2 : nat64", silent_on_trap, my_principal);
  mockIC.run_test_text(
      "file_download_chunk after rewrite", file_download_chunk, did,
      "file_download_chunk",
      "(record { filename = \"two_chunks.bin\"; chunksize = 6 : nat64; "
      "offset = 0 : nat64 })",
      "chunk = blob \"xy\"; offset = 0 : nat64; filesize = 2 : nat64; "
      "chunksize = 2 : nat64;",
      silent_on_trap, my_principal);

  std::remove("two_chunks.bin");

  // -----------------------------------------------------------------------------
  // An upgrade calls canister_pre_upgrade on the old wasm, then
  // canister_post_upgrade on the new one. Start from no history.
  std::remove("upgrade_history.txt");

  mockIC.run_test("canister_pre_upgrade", canister_pre_upgrade, "4449444c0000",
                  "", silent_on_trap, my_principal);
  mockIC.run_test("canister_post_upgrade", canister_post_upgrade,
                  "4449444c0000", "", silent_on_trap, my_principal);

  // '()' -> '(record { pre_upgrade_count = 1 : nat64; post_upgrade_count = 1 : nat64; last_pre_upgrade_caller = "expmt-gtxsw-inftj-ttabj-qhp5s-nozup-n3bbo-k7zvn-dg4he-knac3-lae" })'
  mockIC.run_test(
      "upgrade_history", upgrade_history, "4449444c0000",
      "4449444c016c03f39885ac0171d08a97b40178cdf4e389027801003f6578706d742d67747873772d696e66746a2d747461626a2d71687035732d6e6f7a75702d6e3362626f2d6b377a766e2d64673468652d6b6e6163332d6c616501000000000000000100000000000000",
      silent_on_trap, my_principal);

  std::remove("upgrade_history.txt");

  // returns 1 if any tests failed
  return mockIC.test_summary();
}