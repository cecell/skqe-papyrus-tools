// File names in Skyrim's Data folder are case-insensitive: the game, plugins.txt,
// Skyrim.ccc, the INIs and mod authors spell the same file in different cases.
// Windows does not care; Linux file systems do, and macOS volumes can be made
// either way. ci_resolve finds the file as it is spelled on disk.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <system_error>

#ifdef __APPLE__
#include "platform/platform.h"  // skqe: NameOnDisk
#endif

namespace pextool {

// base / rel, with each component of rel matched regardless of (ASCII) case
// where the exact spelling does not exist. Components that exist in no case are
// kept as given, so the result can name a file to create. On Windows, base / rel.
inline std::filesystem::path ci_resolve(const std::filesystem::path& base, const std::filesystem::path& rel) {
    namespace fs = std::filesystem;
#ifdef _WIN32
    return base / rel;
#else
    std::error_code ec;
    fs::path full = base / rel;
#ifndef __APPLE__
    if (fs::exists(full, ec)) return full;
#endif
    auto lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        return s;
    };
    fs::path cur = base;
    bool missing = false;  // once a component is missing, the rest cannot be found
    for (const fs::path& part : rel) {
        fs::path next = cur / part;
#ifdef __APPLE__
        // A volume that ignores case opens the file however it is spelled, so the
        // volume is asked for the stored name.
        if (!missing && part != "." && part != ".." && part != "/" && !part.empty()) {
            const std::wstring stored = skqe::platform::NameOnDisk(next);
            if (!stored.empty()) next = cur / fs::u8path(skqe::platform::ToUtf8(stored));
        }
#endif
        if (!missing && !fs::exists(next, ec)) {
            const std::string want = lower(part.u8string());
            bool found = false;
            for (fs::directory_iterator it(cur, ec), end; !ec && it != end; it.increment(ec)) {
                if (lower(it->path().filename().u8string()) == want) {
                    next = it->path();
                    found = true;
                    break;
                }
            }
            missing = !found;
        }
        cur = next;
    }
    return cur;
#endif
}

inline std::filesystem::path ci_resolve(const std::filesystem::path& path) {
    return path.has_parent_path() ? ci_resolve(path.parent_path(), path.filename()) : path;
}

}  // namespace pextool
