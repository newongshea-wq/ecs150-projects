#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sstream>
#include <iostream>
#include <map>
#include <string>
#include <algorithm>

#include "DistributedFileSystemService.h"
#include "ClientError.h"
#include "ufs.h"
#include "WwwFormEncodedDict.h"

using namespace std;

DistributedFileSystemService::DistributedFileSystemService(string diskFile) : HttpService("/ds3/") {
  this->fileSystem = new LocalFileSystem(new Disk(diskFile, UFS_BLOCK_SIZE));
}  

static vector<string> pathParts(HTTPRequest *request) {
  vector<string> parts = request->getPathComponents();
  if (!parts.empty())
    parts.erase(parts.begin());
  return parts;
}

static int resolve(LocalFileSystem *fs, const vector<string> &parts) {
  int inum = UFS_ROOT_DIRECTORY_INODE_NUMBER;
  for (const auto &part : parts) {
    inum = fs->lookup(inum, part);
    if (inum < 0)
      throw ClientError::notFound();
  }
  return inum;
}

static void checkResult(int result, bool directoryConflict = false) {
  if (result >= 0)
    return;
  if (result == -ENOTENOUGHSPACE)
    throw ClientError::insufficientStorage();
  if (result == -EINVALIDTYPE && directoryConflict)
    throw ClientError::conflict();
  if (result == -ENOTFOUND)
    throw ClientError::notFound();
  throw ClientError::badRequest();
}

void DistributedFileSystemService::get(HTTPRequest *request, HTTPResponse *response) {
  int inum = resolve(fileSystem, pathParts(request));
  inode_t inode;
  if (fileSystem->stat(inum, &inode) < 0)
    throw ClientError::notFound();
  if (inode.type == UFS_REGULAR_FILE) {
    string data(inode.size, '\0');
    checkResult(fileSystem->read(inum, inode.size ? &data[0] : nullptr, inode.size));
    response->setBody(data);
  } else {
    vector<dir_ent_t> entries(inode.size / sizeof(dir_ent_t));
    checkResult(fileSystem->read(inum, entries.data(), inode.size));
    vector<string> names;
    for (const auto &entry : entries) {
      if (entry.inum < 0 || string(entry.name) == "." || string(entry.name) == "..")
        continue;
      inode_t child;
      checkResult(fileSystem->stat(entry.inum, &child));
      string name = entry.name;
      if (child.type == UFS_DIRECTORY)
        name += '/';
      names.push_back(name);
    }
    sort(names.begin(), names.end());
    string data;
    for (const auto &name : names)
      data += name + "\n";
    response->setBody(data);
  }
}

void DistributedFileSystemService::put(HTTPRequest *request, HTTPResponse *response) {
  vector<string> parts = pathParts(request);
  if (parts.empty())
    throw ClientError::badRequest();
  string data = request->getBody();
  if (data.size() > MAX_FILE_SIZE)
    throw ClientError::badRequest();

  Disk *disk = fileSystem->disk;
  disk->beginTransaction();
  try {
    int inum = UFS_ROOT_DIRECTORY_INODE_NUMBER;
    for (size_t i = 0; i + 1 < parts.size(); i++) {
      inum = fileSystem->create(inum, UFS_DIRECTORY, parts[i]);
      checkResult(inum, true);
    }
    inum = fileSystem->create(inum, UFS_REGULAR_FILE, parts.back());
    checkResult(inum);
    int count = fileSystem->write(inum, data.data(), data.size());
    checkResult(count);
    if (count != static_cast<int>(data.size()))
      throw ClientError::insufficientStorage();
    response->setBody("");
    disk->commit();
  } catch (...) {
    disk->rollback();
    throw;
  }
}

void DistributedFileSystemService::del(HTTPRequest *request, HTTPResponse *response) {
  vector<string> parts = pathParts(request);
  if (parts.empty() || parts.back() == "." || parts.back() == "..")
    throw ClientError::badRequest();
  string name = parts.back();
  parts.pop_back();
  int parent = resolve(fileSystem, parts);
  int target = fileSystem->lookup(parent, name);
  if (target < 0)
    throw ClientError::notFound();

  Disk *disk = fileSystem->disk;
  disk->beginTransaction();
  try {
    checkResult(fileSystem->unlink(parent, name));
    response->setBody("");
    disk->commit();
  } catch (...) {
    disk->rollback();
    throw;
  }
}
