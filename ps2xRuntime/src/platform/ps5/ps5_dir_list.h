#pragma once

#include <string>
#include <vector>

namespace ps2x {

/** One entry of a folder: its full path and whether it is a folder (else a regular file). */
struct Ps5DirEntry {
    std::string path;
    bool isDirectory = false;
};

/**
 * Lists the files and folders directly inside a folder, with open and getdents, sorted by path.
 * @param directory the folder to read
 * @param entries receives each entry
 * @param error receives the call that failed, its path and errno text
 * @return false when the folder could not be read
 */
bool Ps5ListDirectory(const std::string& directory, std::vector<Ps5DirEntry>* entries, std::string* error);

/**
 * Lists every regular file below a folder, walking subfolders, with open and getdents. A PS5 title
 * is refused opendir under /app0, which std::filesystem's directory iterators are built on.
 * @param directory the folder to walk
 * @param files receives the full path of each file, sorted
 * @param error receives the call that failed, its path and errno text
 * @return false when a folder could not be read
 */
bool Ps5ListFilesRecursive(const std::string& directory, std::vector<std::string>* files, std::string* error);

} // namespace ps2x
