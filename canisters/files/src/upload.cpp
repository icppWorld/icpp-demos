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

// The suffix of the temporary file that a chunk at offset 0 is written to
static const char UPLOAD_TMP_SUFFIX[] = ".upload-tmp";

static void upload_error(IC_API &ic_api, const std::string &msg) {
  ic_api.to_wire(CandidTypeVariant{
      "Err",
      CandidTypeVariant{"Other", CandidTypeText{"file_upload_chunk: " + msg}}});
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

  // The temporary files of offset 0 use this suffix: a file of that name
  // would be overwritten by the next upload at offset 0 of its base name
  const std::string suffix{UPLOAD_TMP_SUFFIX};
  if (filename.size() >= suffix.size() &&
      filename.compare(filename.size() - suffix.size(), suffix.size(),
                       suffix) == 0) {
    upload_error(ic_api, "ERROR: a filename may not end in " + suffix);
    return;
  }

  // The 'chunksize' argument is a sanity check of the chunk
  if (chunksize != v.size()) {
    upload_error(ic_api, "ERROR: chunksize (" + std::to_string(chunksize) +
                             ") is not the length of the chunk (" +
                             std::to_string(v.size()) + ")");
    return;
  }
  if (offset > MAX_UPLOAD_FILESIZE - v.size()) {
    upload_error(ic_api, "ERROR: the chunk would end past the largest file "
                         "size (" +
                             std::to_string(MAX_UPLOAD_FILESIZE) + " bytes)");
    return;
  }

  // Offset 0 starts a new file. It is written under a temporary name and
  // renamed over 'filename' only once it is complete, so a failed rewrite
  // keeps the existing file as it was. A later chunk is written in place: when
  // it fails, the file may be partly overwritten.
  std::string path = filename;
  std::ios_base::openmode mode = std::ios::binary | std::ios::out;
  struct stat st;
  bool existed = false;
  if (offset == 0) {
    path = filename + UPLOAD_TMP_SUFFIX;
    mode |= std::ios::trunc; // truncate the file to zero length
  } else {
    existed = stat(filename.c_str(), &st) == 0;
    if (existed) {
      // A later chunk keeps what is written: `out` alone opens like fopen
      // "w", which empties the file before every chunk
      mode |= std::ios::in;
    } // else: a first chunk at an offset creates the file
  }

  // Open an ofstream
  std::ofstream of_stream;
  std::string msg;
  if (!open_ofstream(path, mode, of_stream, msg)) {
    upload_error(ic_api, msg);
    return;
  }

  // Write 'v' to 'path', starting at 'offset'
  of_stream.seekp(offset);
  of_stream.write(reinterpret_cast<const char *>(v.data()), v.size());
  of_stream.close();
  bool ok = !of_stream.fail();
  if (ok && offset == 0) {
    ok = std::rename(path.c_str(), filename.c_str()) == 0;
  }
  if (!ok || stat(filename.c_str(), &st) != 0) {
    if (offset == 0 || !existed) {
      std::remove(path.c_str()); // a failed new file leaves nothing behind
    }
    upload_error(ic_api, "ERROR: failed to write file " + filename);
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