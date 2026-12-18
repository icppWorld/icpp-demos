#include "upload.h"
#include "utils.h"

#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdio.h>
#include <string>
#include <sys/stat.h>

#include "ic_api.h"

void print_file_upload_summary(const std::string &filename,
                               const std::vector<uint8_t> &v,
                               const std::uint64_t &offset) {
  std::string msg;
  msg += filename + ": chunksize=" + std::to_string(v.size()) +
         "; offset=" + std::to_string(offset);
  std::cout << msg << std::endl;
}

// It writes into this canister's memory, so only a controller may call it.
void file_upload_chunk() {
  IC_API ic_api(CanisterUpdate{std::string(__func__)}, false);
  if (!ic_api.is_controller(ic_api.get_caller())) {
    IC_API::trap("file_upload_chunk: only a controller may call it");
  }

  // Get filename and the chunk to write to it
  std::string filename{""};
  std::vector<uint8_t> v;
  uint64_t chunksize{0};
  uint64_t offset{0};

  CandidTypeRecord r_in;
  r_in.append("filename", CandidTypeText{&filename});
  r_in.append("chunk", CandidTypeVecNat8{&v});
  r_in.append("chunksize", CandidTypeNat64{&chunksize});
  r_in.append("offset", CandidTypeNat64{&offset});
  ic_api.from_wire(r_in);

  // Open an ofstream
  std::ofstream of_stream;
  std::string msg;
  std::ios_base::openmode mode = std::ios::binary | std::ios::out;
  struct stat st;
  bool existed = stat(filename.c_str(), &st) == 0;
  if (offset == 0) {
    mode |= std::ios::trunc; // truncate the file to zero length
  } else if (existed) {
    // A later chunk keeps what is written: `out` alone opens like fopen "w",
    // which empties the file before every chunk
    mode |= std::ios::in;
  } // else: a first chunk at an offset creates the file
  if (!open_ofstream(filename, mode, of_stream, msg)) {
    ic_api.to_wire(CandidTypeVariant{
        "Err", CandidTypeVariant{"Other", CandidTypeText{std::string(__func__) +
                                                         ": " + msg}}});
    return;
  }

  // Write 'v' to 'filename', starting at 'offset'
  of_stream.seekp(offset);
  of_stream.write(reinterpret_cast<const char *>(v.data()), v.size());
  of_stream.close();
  if (of_stream.fail() || stat(filename.c_str(), &st) != 0) {
    if (!existed) {
      std::remove(filename.c_str()); // a failed first write leaves no file
    }
    ic_api.to_wire(CandidTypeVariant{
        "Err", CandidTypeVariant{
                   "Other", CandidTypeText{std::string(__func__) +
                                           ": ERROR: failed to write file " +
                                           filename}}});
    return;
  }
  // The size on disk: a chunk written into a longer file keeps its tail
  std::uint64_t filesize = st.st_size;

  print_file_upload_summary(filename, v, offset);

  // Return the status over the wire
  CandidTypeRecord file_upload_record;
  file_upload_record.append("filesize", CandidTypeNat64{filesize});
  ic_api.to_wire(CandidTypeVariant{"Ok", CandidTypeRecord{file_upload_record}});
}