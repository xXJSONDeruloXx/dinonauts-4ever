#pragma once
#include "archive.hpp"
#include <filesystem>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace jeep
{
// Keep the byte spans borrowed by the ISO and BAG readers valid for the
// lifetime of the Disc. Only the OS file cache needs to hold the source data.
class MappedDisc
{
    Bytes view;
    static constexpr int64_t limit = 1024LL * 1024 * 1024;

  public:
    explicit MappedDisc(const std::filesystem::path &path)
    {
#ifdef _WIN32
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            throw std::runtime_error("cannot open ISO");
        LARGE_INTEGER size{};
        HANDLE mapping = nullptr;
        if (GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart <= limit)
            mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
        CloseHandle(file);
        if (!mapping)
            throw std::runtime_error("cannot map ISO");
        auto data = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, size_t(size.QuadPart));
        CloseHandle(mapping);
        if (!data)
            throw std::runtime_error("cannot read ISO mapping");
        view = Bytes(static_cast<const uint8_t *>(data), size_t(size.QuadPart));
#else
        int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0)
            throw std::runtime_error("cannot open ISO");
        struct stat info{};
        void *data = MAP_FAILED;
        if (fstat(fd, &info) == 0 && S_ISREG(info.st_mode) && info.st_size > 0 && info.st_size <= limit)
            data = mmap(nullptr, size_t(info.st_size), PROT_READ, MAP_PRIVATE, fd, 0);
        close(fd);
        if (data == MAP_FAILED)
            throw std::runtime_error("cannot map ISO");
        view = Bytes(static_cast<const uint8_t *>(data), size_t(info.st_size));
#endif
    }
    MappedDisc(const MappedDisc &) = delete;
    MappedDisc &operator=(const MappedDisc &) = delete;
    ~MappedDisc()
    {
#ifdef _WIN32
        UnmapViewOfFile(view.data());
#else
        munmap(const_cast<uint8_t *>(view.data()), view.size());
#endif
    }
    Bytes bytes() const
    {
        return view;
    }
};
} // namespace jeep
