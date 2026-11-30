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

int LocalFileSystem::create(int parentInodeNumber, int type, string name) {
  return 0;
}

int LocalFileSystem::write(int inodeNumber, const void *buffer, int size) {
  return 0;
}

int LocalFileSystem::unlink(int parentInodeNumber, string name) {
  return 0;
}