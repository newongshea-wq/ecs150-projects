#include <vector>
#include <iostream>
#include <string>
#include <algorithm>
#include <cstring>

#include "LocalFileSystem.h"
#include "Disk.h"
#include "ufs.h"

using namespace std;


int main(int argc, char *argv[]) {
  if (argc != 3) {
    cerr << argv[0] << ": diskImageFile inodeNumber" << endl;
    return 1;
  }

  // Parse command line arguments
  /*
  Disk *disk = new Disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem *fileSystem = new LocalFileSystem(disk);
  int inodeNumber = stoi(argv[2]);
  */

  Disk disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem fs(&disk);
  int inum;
  try {
    size_t used;
    inum = stoi(argv[2], &used);
    if (used != strlen(argv[2]))
      throw invalid_argument("inode");
  } catch (...) {
    cerr << "Error reading file" << endl;
    return 1;
  }
  inode_t inode;
  if (fs.stat(inum, &inode) < 0 || inode.type != UFS_REGULAR_FILE) {
    cerr << "Error reading file" << endl;
    return 1;
  }
  vector<char> data(inode.size);
  int count = fs.read(inum, data.data(), inode.size);
  if (count < 0) {
    cerr << "Error reading file" << endl;
    return 1;
  }
  cout << "File blocks\n";
  for (int i = 0; i < (inode.size + UFS_BLOCK_SIZE - 1) / UFS_BLOCK_SIZE; i++)
    cout << inode.direct[i] << '\n';
  cout << "\nFile data\n";
  if (count > 0)
    cout.write(data.data(), count);

  return 0;
}
