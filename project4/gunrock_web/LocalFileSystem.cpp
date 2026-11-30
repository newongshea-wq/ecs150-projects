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

int LocalFileSystem::lookup(int parentInodeNumber, string name) {
  return 0;
}

int LocalFileSystem::stat(int inodeNumber, inode_t *inode) {
  return 0;
}

int LocalFileSystem::read(int inodeNumber, void *buffer, int size) {
  return 0;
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

