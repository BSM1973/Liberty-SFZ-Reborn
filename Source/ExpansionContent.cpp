#include "ExpansionContent.h"
#if JUCE_WINDOWS
 #include <windows.h>
#else
 #include <sys/stat.h>
#endif

namespace reborn {
bool ExpansionContent::directPath(Path path) {
    if (!path.is_absolute()) return false;
    while (path != path.root_path()) {
       #if JUCE_WINDOWS
        const auto attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
       #else
        std::error_code error;
        if (std::filesystem::is_symlink(path, error) || error) return false;
       #endif
        path = path.parent_path();
    }
    return true;
}

std::optional<ExpansionContent::Stamp> ExpansionContent::Stamp::read(const Path& path) {
    if (!directPath(path)) return {};
   #if JUCE_WINDOWS
    const auto handle = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return {};
    const juce::ScopeGuard close{[handle]{ CloseHandle(handle); }};
    BY_HANDLE_FILE_INFORMATION info{};
    FILE_BASIC_INFO basic{};
    if (!GetFileInformationByHandle(handle,&info) || !GetFileInformationByHandleEx(handle, FileBasicInfo,&basic,sizeof(basic))
        || (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) return {};
    return Stamp{(std::uint64_t(info.nFileSizeHigh)<<32) | info.nFileSizeLow,
                 (std::uint64_t(info.nFileIndexHigh)<<32) | info.nFileIndexLow, info.dwVolumeSerialNumber,
                 std::uint64_t(basic.LastWriteTime.QuadPart),std::uint64_t(basic.ChangeTime.QuadPart)};
   #else
    struct stat info{};
    if (::lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode)) return {};
    const auto ns=[](const timespec& t){ return std::uint64_t(t.tv_sec)*1000000000 + std::uint64_t(t.tv_nsec); };
   #if JUCE_MAC
    const auto m=ns(info.st_mtimespec), c=ns(info.st_ctimespec);
   #else
    const auto m=ns(info.st_mtim), c=ns(info.st_ctim);
   #endif
    return Stamp{std::uint64_t(info.st_size),std::uint64_t(info.st_ino),std::uint64_t(info.st_dev),m,c};
   #endif
}
}
