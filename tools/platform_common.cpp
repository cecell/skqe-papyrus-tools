// What every system shares (see platform.hpp).
// SPDX-License-Identifier: GPL-3.0-only
#include "platform.hpp"

#include <algorithm>
#include <cctype>

namespace pextool {

std::string program_of(const std::vector<std::string>& args) {
    auto name = [](const std::string& arg) {
        const size_t cut = arg.find_last_of("/\\");
        return cut == std::string::npos ? arg : arg.substr(cut + 1);
    };
    if (args.empty()) return std::string();
    const std::string first = name(args[0]);
    std::string loader = first;
    std::transform(loader.begin(), loader.end(), loader.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const bool isLoader = loader.rfind("wine", 0) == 0 && loader.find('.') == std::string::npos;
    return isLoader && args.size() > 1 && !args[1].empty() ? name(args[1]) : first;
}

}  // namespace pextool
