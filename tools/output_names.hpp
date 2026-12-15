// Where each script of a set goes in an output folder, settled before anything is
// written: every script gets a file of its own, whatever names they share, and
// who gets which does not depend on threads or on the order a folder is listed in.
//
// output_names: decompiled sources, named after the script each file declares.
// Two files can declare the same one (a renamed backup next to the original).
//
// output_places: compiled scripts, which keep their file name, since the game
// loads a script by it. Two archives can hold the same one.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "inputs.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace pextool {

struct OutputName {
    static constexpr size_t kNone = static_cast<size_t>(-1);
    std::string name;         // without an extension
    size_t takenBy = kNone;   // the item that got the declared name, when this one did not
};

// `items` hold each file name once (effective_scripts); declared[i] is the script
// name inside items[i], empty when it could not be read. The name goes to
//   1. the file called that, the one the game loads for it;
//   2. otherwise the first of those declaring it, by file name.
// The others are named after their own file, and "<file>.2", "<file>.3" if that
// is taken too. Names are compared ignoring case, as the game and Windows do.
inline std::vector<OutputName> output_names(const std::vector<Item>& items, const std::vector<std::string>& declared) {
    auto lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    };
    // A damaged or hostile script can declare anything: never a path.
    auto usable = [](const std::string& n) {
        return !n.empty() && n != "." && n != ".." && std::none_of(n.begin(), n.end(), [](unsigned char c) {
            return c < 0x20 || std::string_view("/\\:*?\"<>|").find(static_cast<char>(c)) != std::string_view::npos;
        });
    };
    std::vector<std::string> stems(items.size());
    std::vector<size_t> order(items.size());
    for (size_t i = 0; i < items.size(); ++i) {
        const std::string& n = items[i].name;
        stems[i] = n.size() > 4 ? n.substr(0, n.size() - 4) : n;  // drop .pex
        order[i] = i;
    }
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return lower(stems[a]) < lower(stems[b]); });

    std::vector<OutputName> out(items.size());
    std::map<std::string, size_t> taken;
    for (size_t i : order) {
        if (usable(declared[i]) && lower(declared[i]) == lower(stems[i])) {
            out[i].name = declared[i];
            taken.emplace(lower(declared[i]), i);
        }
    }
    for (size_t i : order) {
        if (out[i].name.empty() && usable(declared[i]) && taken.emplace(lower(declared[i]), i).second) out[i].name = declared[i];
    }
    for (size_t i : order) {
        if (!out[i].name.empty()) continue;
        if (usable(declared[i])) out[i].takenBy = taken.at(lower(declared[i]));
        std::string name = stems[i];
        for (int n = 2; !taken.emplace(lower(name), i).second; ++n) name = stems[i] + "." + std::to_string(n);
        out[i].name = name;
    }
    return out;
}

struct OutputPlace {
    fs::path path;                          // inside the output folder
    size_t takenBy = OutputName::kNone;     // the item at the top, when this one is in "copies"
    bool repeat = false;                    // the same file as an earlier item: nothing to write
};

// Of several scripts with one file name, the one effective_scripts keeps (a loose
// file beats an archive's copy, a later one an earlier one) goes to the top of the
// folder. Each of the others goes to copies/<archive or folder it came from>/, with
// its file name kept; the game does not look there. Two sources of one name get
// "<name>" and "<name>.2".
inline std::vector<OutputPlace> output_places(const std::vector<Item>& items) {
    auto lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    };
    std::vector<OutputPlace> out(items.size());
    std::set<std::pair<std::string, std::string>> seen;
    std::map<std::string, size_t> top;
    for (size_t i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        std::error_code ec;
        const fs::path real = fs::weakly_canonical(it.file, ec);
        out[i].repeat = !seen.emplace((ec ? it.file : real).u8string(), it.entryPath).second;
        if (out[i].repeat) continue;
        const auto [at, added] = top.emplace(lower(it.name), i);
        if (!added && !(items[at->second].archive.empty() && !it.archive.empty())) at->second = i;
    }
    std::map<std::string, std::string> folderOf;  // source -> its folder under copies
    std::set<std::string> folders;
    for (size_t i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        if (out[i].repeat) continue;
        const size_t winner = top.at(lower(it.name));
        out[i].path = fs::u8path(it.name);
        if (winner == i) continue;
        out[i].takenBy = winner;
        const fs::path source = it.archive.empty() ? it.file.parent_path() : it.archive;
        // Two entries of one name in one archive are in folders of their own there.
        const std::string key = source.u8string() + "|" + (it.archive.empty() ? std::string() : lower(it.entryPath.substr(0, it.entryPath.find_last_of("/\\") + 1)));
        std::string& folder = folderOf[key];
        if (folder.empty()) {
            std::error_code ec;
            std::string base = fs::weakly_canonical(source, ec).filename().u8string();
            if (ec || base.empty()) base = "scripts";
            folder = base;
            for (int n = 2; !folders.insert(lower(folder)).second; ++n) folder = base + "." + std::to_string(n);
        }
        out[i].path = fs::path("copies") / fs::u8path(folder) / fs::u8path(it.name);
    }
    return out;
}

}  // namespace pextool
