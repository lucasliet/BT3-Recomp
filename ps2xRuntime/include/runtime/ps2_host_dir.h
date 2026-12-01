#pragma once
// [ps5] Host folder listing for the runtime's own scans (the CD file index, memory card folders,
// texture packs). On desktop it is std::filesystem's directory iterators; on the PS5 a title is
// refused opendir under /app0, which those iterators are built on, so it goes through open +
// getdents (src/platform/ps5/ps5_dir_list.cpp) instead.
#include <filesystem>
#include <vector>

namespace ps2x::hostdir
{
    struct Entry
    {
        std::filesystem::path path;
        bool isDirectory = false;
    };

    // The files and folders directly inside `dir`, in no particular order. False when the folder
    // cannot be read; `out` then holds whatever was read before the failure.
    bool listDirectory(const std::filesystem::path &dir, std::vector<Entry> &out);

    // Every regular file below `root`, walking subfolders. Unreadable subfolders are skipped on
    // desktop (skip_permission_denied) and end the walk on the PS5. False when nothing could be read.
    bool listFilesRecursive(const std::filesystem::path &root, std::vector<std::filesystem::path> &out);
}
