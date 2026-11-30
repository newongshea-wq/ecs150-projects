#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cstring>

#include "StringUtils.h"
#include "LocalFileSystem.h"
#include "Disk.h"
#include "ufs.h"

using namespace std;

/*
  Use this function with std::sort for directory entries
bool compareByName(const dir_ent_t& a, const dir_ent_t& b) {
    return std::strcmp(a.name, b.name) < 0;
}
*/

int main(int argc, char *argv[]) {
  if (argc != 3) {
    cerr << argv[0] << ": diskImageFile directory" << endl;
    cerr << "For example:" << endl;
    cerr << "    $ " << argv[0] << " tests/disk_images/a.img /a/b" << endl;
    return 1;
  }

  // parse command line arguments
  /*
  Disk *disk = new Disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem *fileSystem = new LocalFileSystem(disk);
  string directory = string(argv[2]);
  */
  
  Disk disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem fs(&disk);
  vector<string> parts = StringUtils::split(argv[2], '/');
  int inum = UFS_ROOT_DIRECTORY_INODE_NUMBER;
  for (const auto &part : parts) {
    inum = fs.lookup(inum, part);
    if (inum < 0) {
      cerr << "Directory not found" << endl;
      return 1;
    }
  }
  inode_t inode;
  if (fs.stat(inum, &inode) < 0) {
    cerr << "Directory not found" << endl;
    return 1;
  }
  if (inode.type == UFS_REGULAR_FILE) {
    cout << inum << '\t' << parts.back() << '\n';
  } else {
    vector<dir_ent_t> entries(inode.size / sizeof(dir_ent_t));
    if (fs.read(inum, entries.data(), inode.size) < 0) {
      cerr << "Directory not found" << endl;
      return 1;
    }
    entries.erase(remove_if(entries.begin(), entries.end(), [](const dir_ent_t &entry) {
      return entry.inum < 0;
    }), entries.end());
    sort(entries.begin(), entries.end(), [](const dir_ent_t &a, const dir_ent_t &b) {
      return strcmp(a.name, b.name) < 0;
    });
    for (const auto &entry : entries) {
      cout << entry.inum << '\t' << entry.name << '\n';
    }
  }

  return 0;
}
