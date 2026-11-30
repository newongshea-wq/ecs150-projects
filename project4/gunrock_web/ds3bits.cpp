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
  if (argc != 2) {
    cerr << argv[0] << ": diskImageFile" << endl;
    return 1;
  }

  // Parse command line arguments
  /*
  Disk *disk = new Disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem *fileSystem = new LocalFileSystem(disk);
  */
  
  Disk disk(argv[1], UFS_BLOCK_SIZE);
  LocalFileSystem fs(&disk);
  super_t super;
  fs.readSuperBlock(&super);
  vector<unsigned char> inodeBitmap(super.inode_bitmap_len * UFS_BLOCK_SIZE);
  vector<unsigned char> dataBitmap(super.data_bitmap_len * UFS_BLOCK_SIZE);
  fs.readInodeBitmap(&super, inodeBitmap.data());
  fs.readDataBitmap(&super, dataBitmap.data());

  cout << "Super\n";
  cout << "inode_region_addr " << super.inode_region_addr << '\n';
  cout << "inode_region_len " << super.inode_region_len << '\n';
  cout << "num_inodes " << super.num_inodes << '\n';
  cout << "data_region_addr " << super.data_region_addr << '\n';
  cout << "data_region_len " << super.data_region_len << '\n';
  cout << "num_data " << super.num_data << "\n\n";
  cout << "Inode bitmap\n";
  for (int i = 0; i < (super.num_inodes + 7) / 8; i++)
    cout << static_cast<unsigned int>(inodeBitmap[i]) << ' ';
  cout << "\n\nData bitmap\n";
  for (int i = 0; i < (super.num_data + 7) / 8; i++)
    cout << static_cast<unsigned int>(dataBitmap[i]) << ' ';
  cout << '\n';

  return 0;
}
