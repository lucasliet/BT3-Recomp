// [ps5] See include/runtime/ps2_host_dir.h.
#include "runtime/ps2_host_dir.h"

#if defined(__PS5__)
#include "ps5_dir_list.h"

#include <string>
#endif

namespace ps2x::hostdir
{
    bool listDirectory(const std::filesystem::path &dir, std::vector<Entry> &out)
    {
        out.clear();
#if defined(__PS5__)
        std::vector<ps2x::Ps5DirEntry> entries;
        std::string error;
        const bool ok = ps2x::Ps5ListDirectory(dir.string(), &entries, &error);
        out.reserve(entries.size());
        for (auto &e : entries)
            out.push_back({std::filesystem::path(std::move(e.path)), e.isDirectory});
        return ok;
#else
        std::error_code ec;
        std::filesystem::directory_iterator it(dir, std::filesystem::directory_options::skip_permission_denied, ec);
        if (ec)
            return false;
        for (const std::filesystem::directory_iterator end; it != end; it.increment(ec))
        {
            if (ec)
                return false;
            std::error_code typeEc;
            const bool isDir = it->is_directory(typeEc);
            if (!isDir && !it->is_regular_file(typeEc))
                continue;
            out.push_back({it->path(), isDir});
        }
        return true;
#endif
    }

    bool listFilesRecursive(const std::filesystem::path &root, std::vector<std::filesystem::path> &out)
    {
        out.clear();
#if defined(__PS5__)
        std::vector<std::string> files;
        std::string error;
        const bool ok = ps2x::Ps5ListFilesRecursive(root.string(), &files, &error);
        out.reserve(files.size());
        for (auto &f : files)
            out.emplace_back(std::move(f));
        return ok || !out.empty();
#else
        std::error_code ec;
        std::filesystem::recursive_directory_iterator it(
            root, std::filesystem::directory_options::skip_permission_denied, ec);
        if (ec)
            return false;
        for (const std::filesystem::recursive_directory_iterator end; it != end; it.increment(ec))
        {
            if (ec)
                break;
            std::error_code typeEc;
            if (it->is_regular_file(typeEc))
                out.push_back(it->path());
        }
        return true;
#endif
    }
}
