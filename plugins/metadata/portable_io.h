#pragma once
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include "windows_io.h"
#include <windows.h>
#else
#include <cerrno>
#include <codecvt>
#include <fcntl.h>
#include <locale>
#include <unistd.h>
#endif
namespace cymetaio {
inline std::string utf8(const std::wstring &s) {
#ifdef _WIN32
    if (s.empty())
        return {};
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0, nullptr,
                                nullptr);
    if (!n)
        throw std::runtime_error("Invalid Unicode");
    std::string out(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n, nullptr, nullptr);
    return out;
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>().to_bytes(s);
#endif
}
inline std::wstring wide(const std::string &s) {
#ifdef _WIN32
    if (s.empty())
        return {};
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
    if (!n)
        throw std::runtime_error("Invalid UTF-8");
    std::wstring out(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n);
    return out;
#else
    return std::wstring_convert<std::codecvt_utf8<wchar_t>>().from_bytes(s);
#endif
}
inline bool validUtf8(const std::string &s) {
    try {
        wide(s);
        return true;
    } catch (...) {
        return false;
    }
}
inline std::filesystem::path path(const wchar_t *s) {
#ifdef _WIN32
    return std::filesystem::path(s);
#else
    return std::filesystem::path(utf8(s));
#endif
}
inline auto openImage(const wchar_t *path, bool writable) {
#ifdef _WIN32
    return Exiv2::ImageFactory::open(std::make_unique<MetadataWindowsIo>(path, writable));
#else
    (void)writable;
    return Exiv2::ImageFactory::open(utf8(path));
#endif
}
// Only the provider's PRIVATE working copy is writable. Exclusive temporary creation
// and flush-before-rename have the same semantics on both operating systems.
class Output {
#ifdef _WIN32
    HANDLE file = INVALID_HANDLE_VALUE;
#else
    int file = -1;
#endif
public:
    explicit Output(const wchar_t *name) {
#ifdef _WIN32
        file = CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            throw std::runtime_error("Cannot create metadata output");
#else
        file = ::open(utf8(name).c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (file < 0)
            throw std::runtime_error("Cannot create metadata output");
#endif
    }
    Output(const Output &) = delete;
    ~Output() { close(); }
    void write(const unsigned char *data, size_t count) {
        while (count) {
#ifdef _WIN32
            DWORD n = 0;
            if (!WriteFile(file, data, DWORD(std::min<size_t>(count, 1 << 20)), &n, nullptr) || !n)
                throw std::runtime_error("Cannot write metadata output");
#else
            auto n = ::write(file, data, std::min<size_t>(count, 1 << 20));
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0)
                throw std::runtime_error("Cannot write metadata output");
#endif
            data += n;
            count -= size_t(n);
        }
    }
    void finish() {
#ifdef _WIN32
        if (!FlushFileBuffers(file))
            throw std::runtime_error("Cannot flush metadata output");
#else
        if (::fsync(file))
            throw std::runtime_error("Cannot flush metadata output");
#endif
        close();
    }
    void close() {
#ifdef _WIN32
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
            file = INVALID_HANDLE_VALUE;
        }
#else
        if (file >= 0) {
            ::close(file);
            file = -1;
        }
#endif
    }
};
inline void replace(const wchar_t *from, const wchar_t *to) {
#ifdef _WIN32
    if (!MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot commit metadata working copy");
#else
    if (::rename(utf8(from).c_str(), utf8(to).c_str()))
        throw std::runtime_error("Cannot commit metadata working copy");
#endif
}
inline void remove(const wchar_t *name) noexcept {
    try {
        std::error_code e;
        std::filesystem::remove(path(name), e);
    } catch (...) {
    }
}
} // namespace cymetaio
