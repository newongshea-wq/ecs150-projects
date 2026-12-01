#include <fstream>
#include <vector>
#include <iostream>
#include <string>

#include <fcntl.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <unistd.h>

#include "LocalFileSystem.h"
#include "Disk.h"
#include "ufs.h"

using namespace std;

int main(int argc, char *argv[]) {
  if (argc != 4) {
    cerr << argv[0] << ": diskImageFile src_file dst_inode" << endl;
    cerr << "For example:" << endl;
    cerr << "    $ " << argv[0] << " tests/disk_images/a.img dthread.cpp 3" << endl;
    return 1;
  }

  // Parse command line arguments
  /*
  Disk *disk = new Disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem *fileSystem = new LocalFileSystem(disk);
  string srcFile = string(argv[2]);
  int dstInode = stoi(argv[3]);
  */
  
  Disk disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem fs(&disk);
  ifstream source(argv[2], ios::binary | ios::ate);
  if (!source) {
    cerr << "Could not open source file" << endl;
    return 1;
  }
  streamoff size = source.tellg();
  if (size < 0 || size > MAX_FILE_SIZE) {
    cerr << "Could not write to dst_file" << endl;
    return 1;
  }
  vector<char> data(size);
  source.seekg(0);
  if (size > 0 && !source.read(data.data(), size)) {
    cerr << "Could not read source file" << endl;
    return 1;
  }
  try {
    size_t used;
    int inum = stoi(argv[3], &used);
    if (used != string(argv[3]).size() || fs.write(inum, data.data(), size) < 0)
      throw invalid_argument("operation");
  } catch (...) {
    cerr << "Could not write to dst_file" << endl;
    return 1;
  }

  return 0;
}
