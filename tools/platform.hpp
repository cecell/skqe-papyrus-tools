// The operating system calls pex makes itself, behind one interface:
// platform_win.cpp, platform_posix.cpp (Linux and macOS), and what they share in
// platform_common.cpp. Finding the game (out_patch.cpp) and running the official
// tools (process.hpp) have their own; plugins, the load order and folder names
// go through skqe, which has a platform layer of its own.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

namespace pextool {

// A file opened for positioned reads and writes.
class RwFile {
public:
    RwFile() = default;
    RwFile(const RwFile&) = delete;
    RwFile& operator=(const RwFile&) = delete;
    ~RwFile() { close(); }

    // On Windows other readers may stay, but the open fails while another
    // program holds the file without sharing writes, rather than changing the
    // bytes underneath it.
    bool open(const std::filesystem::path& path, bool create, std::string& why);
    bool size(uint64_t& out) const;
    bool read_at(uint64_t offset, void* data, size_t n) const;
    bool write_at(uint64_t offset, const void* data, size_t n);
    // To the disk, not just the OS cache.
    bool flush();
    void close();

private:
    intptr_t m_h = -1;  // a HANDLE (INVALID_HANDLE_VALUE is -1) or a file descriptor
};

struct RunningProcess {
    std::string name;  // the program's file name, with its extension
    uint32_t pid = 0;
};

// Every running process. False, with the reason, when the list cannot be read.
bool list_processes(std::vector<RunningProcess>& out, std::string& why);

// The program a command line runs, without its folder. A Windows program under
// Wine shows its own path as the first argument, or the loader's (wine,
// wine64-preloader, wineloader) with the program's path as the second; both with
// / or \ separators. Empty when there is no first argument.
std::string program_of(const std::vector<std::string>& args);

std::tm utc_time(std::time_t t);

// Whether the console window belongs to this process alone and closes with it
// (Windows only).
bool own_console();
bool stdin_is_terminal();

}  // namespace pextool
