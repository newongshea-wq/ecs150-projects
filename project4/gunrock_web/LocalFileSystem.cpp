#include <iostream>
#include <string>
#include <vector>
#include <assert.h>
#include <cstring>
#include <algorithm>

#include "LocalFileSystem.h"
#include "ufs.h"

using namespace std;


LocalFileSystem::LocalFileSystem(Disk *disk) {
  this->disk = disk;
}

void LocalFileSystem::readSuperBlock(super_t *super) {
  unsigned char block[UFS_BLOCK_SIZE];
  disk->readBlock(0, block);
  memcpy(super, block, sizeof(super_t));
}

void LocalFileSystem::readInodeBitmap(super_t *super, unsigned char *inodeBitmap) {
  for (int i = 0; i < super->inode_bitmap_len; i++) {
    disk->readBlock(super->inode_bitmap_addr + i, inodeBitmap + i * UFS_BLOCK_SIZE);
  }
}

void LocalFileSystem::writeInodeBitmap(super_t *super, unsigned char *inodeBitmap) {
  for (int i = 0; i < super->inode_bitmap_len; i++) {
    disk->writeBlock(super->inode_bitmap_addr + i, inodeBitmap + i * UFS_BLOCK_SIZE);
  }
}

void LocalFileSystem::readDataBitmap(super_t *super, unsigned char *dataBitmap) {
  for (int i = 0; i < super->data_bitmap_len; i++) {
    disk->readBlock(super->data_bitmap_addr + i, dataBitmap + i * UFS_BLOCK_SIZE);
  }
}

void LocalFileSystem::writeDataBitmap(super_t *super, unsigned char *dataBitmap) {
  for (int i = 0; i < super->data_bitmap_len; i++) {
    disk->writeBlock(super->data_bitmap_addr + i, dataBitmap + i * UFS_BLOCK_SIZE);
  }
}

void LocalFileSystem::readInodeRegion(super_t *super, inode_t *inodes) {
  unsigned char block[UFS_BLOCK_SIZE];
  int bytes = super->num_inodes * sizeof(inode_t);
  unsigned char *table = reinterpret_cast<unsigned char *>(inodes);
  for (int i = 0; i < super->inode_region_len; i++) {
    int offset = i * UFS_BLOCK_SIZE;
    int count = min(UFS_BLOCK_SIZE, bytes - offset);
    disk->readBlock(super->inode_region_addr + i, block);
    memcpy(table + offset, block, count);
  }
}

void LocalFileSystem::writeInodeRegion(super_t *super, inode_t *inodes) {
  unsigned char block[UFS_BLOCK_SIZE];
  int bytes = super->num_inodes * sizeof(inode_t);
  unsigned char *table = reinterpret_cast<unsigned char *>(inodes);
  for (int i = 0; i < super->inode_region_len; i++) {
    int offset = i * UFS_BLOCK_SIZE;
    int count = min(UFS_BLOCK_SIZE, bytes - offset);
    disk->readBlock(super->inode_region_addr + i, block);
    memcpy(block, table + offset, count);
    disk->writeBlock(super->inode_region_addr + i, block);
  }
}

static int blocksFor(int size) {
  return (size + UFS_BLOCK_SIZE - 1) / UFS_BLOCK_SIZE;
}

static bool allocated(const vector<unsigned char> &bitmap, int index) {
  return (bitmap[index / 8] & (1u << (index % 8))) != 0;
}

int LocalFileSystem::lookup(int parentInodeNumber, string name) {
  inode_t parent;
  if (stat(parentInodeNumber, &parent) < 0 || parent.type != UFS_DIRECTORY)
    return -EINVALIDINODE;

  vector<dir_ent_t> entries(parent.size / sizeof(dir_ent_t));
  int result = read(parentInodeNumber, entries.data(), parent.size);
  if (result < 0)
    return result;
  for (const auto &entry : entries) {
    if (entry.inum >= 0 && name == entry.name)
      return entry.inum;
  }
  return -ENOTFOUND;
}

int LocalFileSystem::stat(int inodeNumber, inode_t *inode) {
  super_t super;
  readSuperBlock(&super);
  if (inodeNumber < 0 || inodeNumber >= super.num_inodes)
    return -EINVALIDINODE;

  vector<unsigned char> bitmap(super.inode_bitmap_len * UFS_BLOCK_SIZE);
  readInodeBitmap(&super, bitmap.data());
  if (!allocated(bitmap, inodeNumber))
    return -EINVALIDINODE;

  vector<inode_t> inodes(super.num_inodes);
  readInodeRegion(&super, inodes.data());
  *inode = inodes[inodeNumber];
  return 0;
}

int LocalFileSystem::read(int inodeNumber, void *buffer, int size) {
  if (size < 0)
    return -EINVALIDSIZE;
  inode_t inode;
  int result = stat(inodeNumber, &inode);
  if (result < 0)
    return result;

  int bytes = min(size, inode.size);
  unsigned char block[UFS_BLOCK_SIZE];
  unsigned char *output = static_cast<unsigned char *>(buffer);
  for (int i = 0; i < blocksFor(bytes); i++) {
    int offset = i * UFS_BLOCK_SIZE;
    int count = min(UFS_BLOCK_SIZE, bytes - offset);
    disk->readBlock(inode.direct[i], block);
    memcpy(output + offset, block, count);
  }
  return bytes;
}

static void setAllocated(vector<unsigned char> &bitmap, int index, bool value) {
  unsigned char mask = 1u << (index % 8);
  if (value)
    bitmap[index / 8] |= mask;
  else
    bitmap[index / 8] &= ~mask;
}

static int allocateLowest(vector<unsigned char> &bitmap, int count) {
  for (int i = 0; i < count; i++) {
    if (!allocated(bitmap, i)) {
      setAllocated(bitmap, i, true);
      return i;
    }
  }
  return -1;
}

static int freeCount(const vector<unsigned char> &bitmap, int count) {
  int free = 0;
  for (int i = 0; i < count; i++) {
    if (!allocated(bitmap, i))
      free++;
  }
  return free;
}

static bool validName(const string &name) {
  return !name.empty() && name.size() < DIR_ENT_NAME_SIZE &&
         name.find('/') == string::npos && name.find('\0') == string::npos;
}

static dir_ent_t makeEntry(const string &name, int inum) {
  dir_ent_t entry = {};
  memcpy(entry.name, name.c_str(), name.size() + 1);
  entry.inum = inum;
  return entry;
}

static int resizeData(super_t &super, inode_t &inode,
                      vector<unsigned char> &bitmap, int size) {
  int oldBlocks = blocksFor(inode.size);
  int newBlocks = blocksFor(size);
  if (newBlocks - oldBlocks > freeCount(bitmap, super.num_data))
    return -ENOTENOUGHSPACE;
  for (int i = oldBlocks; i < newBlocks; i++) {
    int index = allocateLowest(bitmap, super.num_data);
    inode.direct[i] = super.data_region_addr + index;
  }
  for (int i = newBlocks; i < oldBlocks; i++) {
    setAllocated(bitmap, inode.direct[i] - super.data_region_addr, false);
    inode.direct[i] = -1;
  }
  inode.size = size;
  return 0;
}

static void storeData(Disk *disk, const inode_t &inode, const void *buffer) {
  const unsigned char *input = static_cast<const unsigned char *>(buffer);
  for (int i = 0; i < blocksFor(inode.size); i++) {
    unsigned char block[UFS_BLOCK_SIZE] = {};
    int offset = i * UFS_BLOCK_SIZE;
    int count = min(UFS_BLOCK_SIZE, inode.size - offset);
    memcpy(block, input + offset, count);
    disk->writeBlock(inode.direct[i], block);
  }
}

int LocalFileSystem::create(int parentInodeNumber, int type, string name) {
  if (!validName(name))
    return -EINVALIDNAME;
  if (type != UFS_DIRECTORY && type != UFS_REGULAR_FILE)
    return -EINVALIDTYPE;
  inode_t parent;
  if (stat(parentInodeNumber, &parent) < 0 || parent.type != UFS_DIRECTORY)
    return -EINVALIDINODE;

  int existing = lookup(parentInodeNumber, name);
  if (existing >= 0) {
    inode_t inode;
    if (stat(existing, &inode) < 0)
      return -EINVALIDINODE;
    return inode.type == type ? existing : -EINVALIDTYPE;
  }

  super_t super;
  readSuperBlock(&super);
  vector<unsigned char> inodeBitmap(super.inode_bitmap_len * UFS_BLOCK_SIZE);
  vector<unsigned char> dataBitmap(super.data_bitmap_len * UFS_BLOCK_SIZE);
  vector<inode_t> inodes(super.num_inodes);
  readInodeBitmap(&super, inodeBitmap.data());
  readDataBitmap(&super, dataBitmap.data());
  readInodeRegion(&super, inodes.data());

  vector<dir_ent_t> entries(parent.size / sizeof(dir_ent_t));
  read(parentInodeNumber, entries.data(), parent.size);
  int inum = allocateLowest(inodeBitmap, super.num_inodes);
  if (inum < 0)
    return -ENOTENOUGHSPACE;

  auto slot = find_if(entries.begin(), entries.end(), [](const dir_ent_t &entry) {
    return entry.inum < 0;
  });
  if (slot == entries.end())
    entries.push_back(makeEntry(name, inum));
  else
    *slot = makeEntry(name, inum);
  int parentSize = entries.size() * sizeof(dir_ent_t);
  if (parentSize > MAX_FILE_SIZE)
    return -ENOTENOUGHSPACE;

  inode_t child = {};
  child.type = type;
  fill(child.direct, child.direct + DIRECT_PTRS, -1);
  vector<dir_ent_t> childEntries;
  if (type == UFS_DIRECTORY) {
    childEntries.push_back(makeEntry(".", inum));
    childEntries.push_back(makeEntry("..", parentInodeNumber));
    if (resizeData(super, child, dataBitmap, childEntries.size() * sizeof(dir_ent_t)) < 0)
      return -ENOTENOUGHSPACE;
  }
  if (resizeData(super, parent, dataBitmap, parentSize) < 0)
    return -ENOTENOUGHSPACE;

  storeData(disk, child, childEntries.data());
  storeData(disk, parent, entries.data());
  inodes[inum] = child;
  inodes[parentInodeNumber] = parent;
  writeInodeRegion(&super, inodes.data());
  writeInodeBitmap(&super, inodeBitmap.data());
  writeDataBitmap(&super, dataBitmap.data());
  return inum;
}

int LocalFileSystem::write(int inodeNumber, const void *buffer, int size) {
  if (size < 0 || size > MAX_FILE_SIZE)
    return -EINVALIDSIZE;
  inode_t inode;
  if (stat(inodeNumber, &inode) < 0)
    return -EINVALIDINODE;
  if (inode.type != UFS_REGULAR_FILE)
    return -EINVALIDTYPE;

  super_t super;
  readSuperBlock(&super);
  vector<unsigned char> dataBitmap(super.data_bitmap_len * UFS_BLOCK_SIZE);
  vector<inode_t> inodes(super.num_inodes);
  readDataBitmap(&super, dataBitmap.data());
  readInodeRegion(&super, inodes.data());

  int capacity = min(DIRECT_PTRS, blocksFor(inode.size) + freeCount(dataBitmap, super.num_data));
  int count = min(size, capacity * UFS_BLOCK_SIZE);
  resizeData(super, inode, dataBitmap, count);
  storeData(disk, inode, buffer);
  inodes[inodeNumber] = inode;
  writeInodeRegion(&super, inodes.data());
  writeDataBitmap(&super, dataBitmap.data());
  return count;
}

int LocalFileSystem::unlink(int parentInodeNumber, string name) {
  if (!validName(name))
    return -EINVALIDNAME;
  if (name == "." || name == "..")
    return -EUNLINKNOTALLOWED;
  inode_t parent;
  if (stat(parentInodeNumber, &parent) < 0 || parent.type != UFS_DIRECTORY)
    return -EINVALIDINODE;
  int inum = lookup(parentInodeNumber, name);
  if (inum == -ENOTFOUND)
    return 0;
  inode_t child;
  if (inum < 0 || stat(inum, &child) < 0)
    return -EINVALIDINODE;
  if (child.type == UFS_DIRECTORY) {
    vector<dir_ent_t> childEntries(child.size / sizeof(dir_ent_t));
    read(inum, childEntries.data(), child.size);
    for (const auto &entry : childEntries) {
      if (entry.inum >= 0 && string(entry.name) != "." && string(entry.name) != "..")
        return -EDIRNOTEMPTY;
    }
  }

  super_t super;
  readSuperBlock(&super);
  vector<unsigned char> inodeBitmap(super.inode_bitmap_len * UFS_BLOCK_SIZE);
  vector<unsigned char> dataBitmap(super.data_bitmap_len * UFS_BLOCK_SIZE);
  vector<inode_t> inodes(super.num_inodes);
  readInodeBitmap(&super, inodeBitmap.data());
  readDataBitmap(&super, dataBitmap.data());
  readInodeRegion(&super, inodes.data());

  vector<dir_ent_t> entries(parent.size / sizeof(dir_ent_t));
  read(parentInodeNumber, entries.data(), parent.size);
  entries.erase(remove_if(entries.begin(), entries.end(), [&](const dir_ent_t &entry) {
    return entry.inum < 0 || name == entry.name;
  }), entries.end());
  resizeData(super, child, dataBitmap, 0);
  resizeData(super, parent, dataBitmap, entries.size() * sizeof(dir_ent_t));
  setAllocated(inodeBitmap, inum, false);
  inodes[inum] = child;
  inodes[parentInodeNumber] = parent;
  storeData(disk, parent, entries.data());
  writeInodeRegion(&super, inodes.data());
  writeInodeBitmap(&super, inodeBitmap.data());
  writeDataBitmap(&super, dataBitmap.data());
  return 0;
}

