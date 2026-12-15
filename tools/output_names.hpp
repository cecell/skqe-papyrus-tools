// File names for a folder of decompiled scripts. Each is named after the script
// it declares, and two files can declare the same one (a renamed backup next to
// the original): every script still gets a file of its own, and which one gets
// the name does not depend on threads or on the order a folder is listed in.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "inputs.hpp"

#include <algorithm>
#include <cctype>
#include <map>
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

}  // namespace pextool
