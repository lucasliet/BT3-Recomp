// Built without libarchive (PS2X_ENABLE_FRONTEND_ARCHIVE=OFF, the PS5 title): the install wizard
// still names ArchiveExtractJob for compressed dumps and texture packs, so the job exists and
// reports that this build cannot unpack archives instead of leaving the link unresolved.
#include "frontend/archive_x.h"

namespace
{
    const char *const kNoArchiveSupport =
        "this build has no archive support (libarchive is not linked); extract the file first";
}

namespace archivex
{
    bool totalBytes(const std::string &, std::uint64_t *total, std::string *err)
    {
        if (total)
            *total = 0;
        if (err)
            *err = kNoArchiveSupport;
        return false;
    }

    bool extract(const std::string &, const std::string &, const ProgressFn &, std::string *err)
    {
        if (err)
            *err = kNoArchiveSupport;
        return false;
    }
}

ArchiveExtractJob::~ArchiveExtractJob()
{
    join();
}

void ArchiveExtractJob::start(const std::string &, const std::string &)
{
    {
        std::lock_guard<std::mutex> lock(m_errMutex);
        m_err = kNoArchiveSupport;
    }
    m_ok.store(false, std::memory_order_relaxed);
    m_done.store(true, std::memory_order_release);
}

std::string ArchiveExtractJob::error() const
{
    std::lock_guard<std::mutex> lock(m_errMutex);
    return m_err;
}

void ArchiveExtractJob::join()
{
    if (m_thread.joinable())
        m_thread.join();
}
