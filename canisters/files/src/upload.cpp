#include "upload.h"
#include "utils.h"

#include <algorithm>
#include <cctype>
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

// The temporary file that a chunk at offset 0 is written to, in the folder of
// the file: a rename within one folder stays on one filesystem. One fixed,
// short name: it adds nothing to the length of the caller's filename. An
// upload runs in one message, so no two uploads use it at the same time.
static const char UPLOAD_TMP_FILENAME[] = ".file_upload_chunk.tmp";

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

  // A NUL ends the name that the filesystem sees: refuse it, so that the
  // checks below see the same name as the filesystem
  if (filename.find('\0') != std::string::npos) {
    upload_error(ic_api, "ERROR: a filename may not contain a NUL character");
    return;
  }

  // The temporary file is not for uploads: the next upload at offset 0
  // would overwrite it. Its name is refused in any folder and in any case, so
  // that no other spelling of its path gets through, also on a host whose
  // filesystem ignores case (a native build).
  std::string::size_type slash = filename.find_last_of("/\\");
  std::string folder =
      slash == std::string::npos ? "" : filename.substr(0, slash + 1);
  std::string basename = filename.substr(folder.size());
  std::transform(basename.begin(), basename.end(), basename.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  if (basename == UPLOAD_TMP_FILENAME) {
    upload_error(ic_api, "ERROR: the filename " + filename + " is reserved");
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
    path = folder + UPLOAD_TMP_FILENAME;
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
    upload_error(
        ic_api,
        "ERROR: failed to open ofstream for file " + filename +
            (offset == 0 ? " (via the temporary file " + path + ")" : ""));
    return;
  }

  // Write 'v' to 'path', starting at 'offset'
  of_stream.seekp(offset);
  of_stream.write(reinterpret_cast<const char *>(v.data()), v.size());
  of_stream.close();
  bool ok = !of_stream.fail();
  if (ok && offset == 0) {
    // On the IC (stable-fs) and POSIX, rename replaces an existing file. A
    // native build on Windows refuses to: there the rewrite returns Err and
    // keeps the old file.
    if (std::rename(path.c_str(), filename.c_str()) != 0) {
      std::remove(path.c_str());
      upload_error(ic_api, "ERROR: failed to move the temporary file " + path +
                               " to " + filename);
      return;
    }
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