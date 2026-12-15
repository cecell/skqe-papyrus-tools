// Windows (see platform.hpp).
// SPDX-License-Identifier: GPL-3.0-only
#ifdef _WIN32
#include "platform.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <tlhelp32.h>

#include <cstdio>

namespace pextool {

namespace {
HANDLE handle(intptr_t h) { return reinterpret_cast<HANDLE>(h); }

OVERLAPPED at(uint64_t offset) {
    OVERLAPPED ov{};
    ov.Offset = static_cast<DWORD>(offset);
    ov.OffsetHigh = static_cast<DWORD>(offset >> 32);
    return ov;
}
}  // namespace

bool RwFile::open(const std::filesystem::path& path, bool create, std::string& why) {
    close();
    m_h = reinterpret_cast<intptr_t>(CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                                 create ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (handle(m_h) == INVALID_HANDLE_VALUE) {
        const DWORD e = GetLastError();
        why = "cannot open for writing (Windows error " + std::to_string(e) + ")";
        if (e == ERROR_SHARING_VIOLATION) why += "; another program holds it open, is the game or a manager running?";
        if (e == ERROR_ACCESS_DENIED) why += "; the file is read-only or the folder is protected";
        return false;
    }
    return true;
}

bool RwFile::size(uint64_t& out) const {
    LARGE_INTEGER n;
    if (!GetFileSizeEx(handle(m_h), &n)) return false;
    out = static_cast<uint64_t>(n.QuadPart);
    return true;
}

bool RwFile::read_at(uint64_t offset, void* data, size_t n) const {
    OVERLAPPED ov = at(offset);
    DWORD got = 0;
    return ReadFile(handle(m_h), data, static_cast<DWORD>(n), &got, &ov) && got == n;
}

bool RwFile::write_at(uint64_t offset, const void* data, size_t n) {
    OVERLAPPED ov = at(offset);
    DWORD put = 0;
    return WriteFile(handle(m_h), data, static_cast<DWORD>(n), &put, &ov) && put == n;
}

bool RwFile::flush() { return FlushFileBuffers(handle(m_h)) != 0; }

void RwFile::close() {
    if (handle(m_h) != INVALID_HANDLE_VALUE) CloseHandle(handle(m_h));
    m_h = -1;
}

bool list_processes(std::vector<RunningProcess>& out, std::string& why) {
    out.clear();
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        why = "cannot list the running processes (Windows error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof entry;
    bool more = Process32FirstW(snapshot, &entry) != 0;
    if (!more && GetLastError() != ERROR_NO_MORE_FILES) {
        why = "cannot list the running processes (Windows error " + std::to_string(GetLastError()) + ")";
        CloseHandle(snapshot);
        return false;
    }
    for (; more; more = Process32NextW(snapshot, &entry) != 0) {
        out.push_back({std::filesystem::path(entry.szExeFile).u8string(), static_cast<uint32_t>(entry.th32ProcessID)});
    }
    CloseHandle(snapshot);
    return true;
}

std::tm utc_time(std::time_t t) {
    std::tm tm{};
    gmtime_s(&tm, &t);
    return tm;
}

bool own_console() {
    DWORD pids[2];
    return GetConsoleProcessList(pids, 2) == 1;
}

bool stdin_is_terminal() { return _isatty(_fileno(stdin)) != 0; }

}  // namespace pextool
#endif
