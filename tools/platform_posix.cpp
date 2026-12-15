// Linux and macOS (see platform.hpp).
// SPDX-License-Identifier: GPL-3.0-only
#ifndef _WIN32
#include "platform.hpp"

#include <cerrno>
#include <cstring>

#include <fcntl.h>
#include <unistd.h>

#ifdef __APPLE__
#include <sys/sysctl.h>
#else
#include <algorithm>
#include <cctype>
#include <fstream>
#endif

namespace pextool {

bool RwFile::open(const std::filesystem::path& path, bool create, std::string& why) {
    close();
    m_h = ::open(path.c_str(), (create ? (O_RDWR | O_CREAT) : O_RDWR) | O_CLOEXEC, 0644);
    if (m_h < 0) {
        why = "cannot open for writing (errno " + std::to_string(errno) + ")";
        return false;
    }
    return true;
}

bool RwFile::size(uint64_t& out) const {
    const off_t end = ::lseek(static_cast<int>(m_h), 0, SEEK_END);
    if (end < 0) return false;
    out = static_cast<uint64_t>(end);
    return true;
}

bool RwFile::read_at(uint64_t offset, void* data, size_t n) const {
    return ::pread(static_cast<int>(m_h), data, n, static_cast<off_t>(offset)) == static_cast<ssize_t>(n);
}

bool RwFile::write_at(uint64_t offset, const void* data, size_t n) {
    return ::pwrite(static_cast<int>(m_h), data, n, static_cast<off_t>(offset)) == static_cast<ssize_t>(n);
}

bool RwFile::flush() {
    const int fd = static_cast<int>(m_h);
#ifdef __APPLE__
    // macOS's fsync stops at the drive's own cache; F_FULLFSYNC goes past it, as
    // FlushFileBuffers does. Some file systems (network shares, FAT) refuse it.
    if (::fcntl(fd, F_FULLFSYNC) == 0) return true;
#endif
    return ::fsync(fd) == 0;
}

void RwFile::close() {
    if (m_h >= 0) ::close(static_cast<int>(m_h));
    m_h = -1;
}

#ifdef __APPLE__

namespace {
// A process's command line. False for a process of another user, or one that ended.
bool command_line(pid_t pid, std::vector<char>& buf, std::vector<std::string>& args) {
    args.clear();
    int mib[3] = {CTL_KERN, KERN_PROCARGS2, pid};
    size_t size = buf.size();
    if (::sysctl(mib, 3, buf.data(), &size, nullptr, 0) != 0 || size < sizeof(int)) return false;
    // argc, the executable's path, padding NULs, then the arguments.
    int argc = 0;
    std::memcpy(&argc, buf.data(), sizeof argc);
    const char* p = buf.data() + sizeof argc;
    const char* const end = buf.data() + size;
    p += ::strnlen(p, static_cast<size_t>(end - p));
    while (p < end && *p == '\0') ++p;
    for (int i = 0; i < argc && p < end; ++i) {
        const size_t n = ::strnlen(p, static_cast<size_t>(end - p));
        args.emplace_back(p, n);
        p += n;
        if (p < end) ++p;
    }
    return !args.empty();
}
}  // namespace

bool list_processes(std::vector<RunningProcess>& out, std::string& why) {
    out.clear();
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL, 0};
    std::vector<kinfo_proc> all;
    for (int attempt = 0;; ++attempt) {
        size_t size = 0;
        int rc = ::sysctl(mib, 4, nullptr, &size, nullptr, 0);
        if (rc == 0) {
            all.resize(size / sizeof(kinfo_proc) + 64);  // room for what starts in between
            size = all.size() * sizeof(kinfo_proc);
            rc = ::sysctl(mib, 4, all.data(), &size, nullptr, 0);
        }
        if (rc == 0) {
            all.resize(size / sizeof(kinfo_proc));
            break;
        }
        if (errno != ENOMEM || attempt == 5) {
            why = std::string("cannot list the running processes (sysctl: ") + std::strerror(errno) + ")";
            return false;
        }
    }
    int argMax = 0;
    size_t argMaxSize = sizeof argMax;
    int argMib[2] = {CTL_KERN, KERN_ARGMAX};
    if (::sysctl(argMib, 2, &argMax, &argMaxSize, nullptr, 0) != 0 || argMax <= 0) argMax = 1 << 20;
    std::vector<char> buf(static_cast<size_t>(argMax));
    std::vector<std::string> args;
    for (const kinfo_proc& p : all) {
        const pid_t pid = p.kp_proc.p_pid;
        std::string name;
        if (command_line(pid, buf, args)) name = program_of(args);
        // The kernel's own name for it, cut at 16 bytes.
        if (name.empty()) name.assign(p.kp_proc.p_comm, ::strnlen(p.kp_proc.p_comm, sizeof p.kp_proc.p_comm));
        if (!name.empty()) out.push_back({std::move(name), static_cast<uint32_t>(pid)});
    }
    return true;
}

#else

// /proc/<pid>: cmdline holds the arguments, each ended by a NUL; comm is the
// kernel's own name, cut at 15 bytes.
bool list_processes(std::vector<RunningProcess>& out, std::string& why) {
    namespace fs = std::filesystem;
    out.clear();
    std::error_code ec;
    fs::directory_iterator it("/proc", ec), end;
    if (ec) {
        why = "cannot list the running processes (/proc: " + ec.message() + ")";
        return false;
    }
    for (; !ec && it != end; it.increment(ec)) {
        const std::string pid = it->path().filename().string();
        if (pid.empty() || !std::all_of(pid.begin(), pid.end(), [](unsigned char c) { return std::isdigit(c); })) continue;
        std::ifstream f(it->path() / "cmdline", std::ios::binary);
        std::vector<std::string> args;
        std::string arg;
        while (args.size() < 2 && std::getline(f, arg, '\0')) args.push_back(arg);
        std::string name = program_of(args);
        if (name.empty()) {
            std::ifstream c(it->path() / "comm");
            std::getline(c, name);
        }
        if (!name.empty()) out.push_back({std::move(name), static_cast<uint32_t>(std::stoul(pid))});
    }
    return true;
}

#endif

std::tm utc_time(std::time_t t) {
    std::tm tm{};
    gmtime_r(&t, &tm);
    return tm;
}

bool own_console() { return false; }
bool stdin_is_terminal() { return ::isatty(STDIN_FILENO) != 0; }

}  // namespace pextool
#endif
