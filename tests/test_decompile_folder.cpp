// pex decompile into a folder, run as the program: every script gets a file of
// its own with its own text, the same at any thread count, and a script whose
// name is taken is reported. The program to test is the first argument.
// SPDX-License-Identifier: GPL-3.0-only
#include "output_names.hpp"
#include "process.hpp"

#include "papyrus/compile.hpp"
#include "papyrus/decompile.hpp"
#include "papyrus/pex.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace pex = papyrus::pex;
namespace psc = papyrus::psc;

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            ++g_failures;                                                        \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                        \
    } while (0)

// A script declaring `name`, with `functions` functions called after `tag`.
static pex::Script script(const std::string& name, const std::string& tag, int functions) {
    psc::SourceFile src;
    src.name = name;
    src.path = name + ".psc";
    src.text = "Scriptname " + name + "\n";
    for (int i = 0; i < functions; ++i) {
        const std::string n = tag + std::to_string(i);
        src.text += "Int Function " + n + "(Int a)\n    If a > " + std::to_string(i) + "\n        Return a * 2\n    EndIf\n    Return a + " +
                    std::to_string(i) + "\nEndFunction\n";
    }
    pex::Script out;
    std::vector<psc::Diagnostic> diags;
    CHECK(psc::compile(src, psc::CompileOptions{}, out, diags));
    return out;
}

static std::string slurp(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

static std::map<std::string, std::string> folder(const fs::path& dir) {
    std::map<std::string, std::string> out;
    std::error_code ec;
    for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) out[e.path().filename().u8string()] = slurp(e.path());
    return out;
}

static void put(const fs::path& file, const pex::Script& s) {
    fs::create_directories(file.parent_path());
    std::string err;
    CHECK(pex::write_file(s, file, &err) == pex::Status::Ok);
}

static bool contains(const std::string& s, const std::string& what) { return s.find(what) != std::string::npos; }

static pextool::RunResult decompile(const fs::path& program, const fs::path& in, const fs::path& out, int threads) {
    const pextool::RunResult r =
        pextool::run(program, {"decompile", in.u8string(), "--out", out.u8string(), "--threads", std::to_string(threads)}, in);
    CHECK(r.started && r.exitCode == 0);
    return r;
}

// Two files declaring one script. Before the fix both were written to one file
// by two threads at once: one text was lost, and the file could hold part of each.
static void test_same_declared_name(const fs::path& program, const fs::path& base) {
    const int kPairs = 12;
    std::map<std::string, std::string> want;
    for (int i = 0; i < kPairs; ++i) {
        const std::string name = "Clash" + std::to_string(i);
        const pex::Script original = script(name, "Original", 400), other = script(name, "Other", 399 - i);
        put(base / "in" / (name + ".pex"), original);
        put(base / "in" / (name + "_old.pex"), other);
        want[name + ".psc"] = pex::decompile(original).source;
        want[name + "_old.psc"] = pex::decompile(other).source;
    }
    // Neither file is called Shared: the first by file name gets the name.
    const pex::Script a = script("Shared", "FromA", 5), b = script("Shared", "FromB", 6);
    put(base / "in" / "bb.pex", b);
    put(base / "in" / "aa.pex", a);
    want["Shared.psc"] = pex::decompile(a).source;
    want["bb.psc"] = pex::decompile(b).source;

    for (int round = 0; round < 8; ++round) {
        const fs::path out = base / ("out" + std::to_string(round));
        const pextool::RunResult r = decompile(program, base / "in", out, round == 0 ? 1 : 16);
        const std::map<std::string, std::string> got = folder(out);
        CHECK(got.size() == want.size());
        for (const auto& [file, text] : want) {
            const auto f = got.find(file);
            CHECK(f != got.end());
            if (f != got.end()) CHECK(f->second == text);
        }
        CHECK(contains(r.output, "Clash3.pex and "));
        CHECK(contains(r.output, "Clash3_old.pex both declare the script Clash3: the first is written as Clash3.psc, the second as Clash3_old.psc"));
        CHECK(contains(r.output, "bb.pex both declare the script Shared: the first is written as Shared.psc, the second as bb.psc"));
    }
}

// Two copies of one file name: the later folder's is written, the other is named.
static void test_same_file_name(const fs::path& program, const fs::path& base) {
    const pex::Script first = script("Twice", "First", 3), second = script("Twice", "Second", 3);
    put(base / "in" / "B" / "Twice.pex", second);
    put(base / "in" / "a" / "twice.pex", first);
    put(base / "in" / "Alone.pex", script("Alone", "Alone", 1));
    const pextool::RunResult r = decompile(program, base / "in", base / "out", 4);
    const std::map<std::string, std::string> got = folder(base / "out");
    CHECK(got.size() == 2 && got.count("Twice.psc") && got.count("Alone.psc"));
    if (got.count("Twice.psc")) CHECK(got.at("Twice.psc") == pex::decompile(second).source);
    CHECK(contains(r.output, "copies not written") && contains(r.output, "twice.pex (written: "));
    // Nothing to say when nothing clashes.
    const pextool::RunResult quiet = decompile(program, base / "in" / "B", base / "in" / "B", 4);
    CHECK(!contains(quiet.output, "warning"));
}

static void test_output_names() {
    auto names = [](const std::vector<std::pair<std::string, std::string>>& v) {  // file, declared
        std::vector<pextool::Item> items(v.size());
        std::vector<std::string> declared;
        for (size_t i = 0; i < v.size(); ++i) {
            items[i].name = v[i].first;
            declared.push_back(v[i].second);
        }
        return pextool::output_names(items, declared);
    };
    auto n = names({{"foo_.pex", "Foo"}, {"foo.pex", "Foo"}, {"bar.pex", "Baz"}});
    CHECK(n[0].name == "foo_" && n[0].takenBy == 1);
    CHECK(n[1].name == "Foo" && n[1].takenBy == pextool::OutputName::kNone);
    CHECK(n[2].name == "Baz" && n[2].takenBy == pextool::OutputName::kNone);
    // The order given does not matter; a name in another case is the same name.
    n = names({{"c.pex", "X"}, {"b.pex", "x"}});
    CHECK(n[0].name == "c" && n[0].takenBy == 1 && n[1].name == "x");
    // The loser's own file name is taken as well.
    n = names({{"a.pex", "X"}, {"b.pex", "X"}, {"d.pex", "B"}});
    CHECK(n[0].name == "X" && n[1].name == "b.2" && n[2].name == "B");
    // Never a path out of the folder; an unreadable script is named after its file.
    n = names({{"a.pex", "..\\..\\evil"}, {"b.pex", "/etc/evil"}, {"c.pex", ""}, {"d.pex", ".."}});
    CHECK(n[0].name == "a" && n[1].name == "b" && n[2].name == "c" && n[3].name == "d");
    CHECK(n[0].takenBy == pextool::OutputName::kNone);
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: skqe_decompile_folder_tests <pex>\n");
        return 2;
    }
    const fs::path program = fs::absolute(fs::u8path(argv[1]));
    const fs::path dir = fs::temp_directory_path() / ("skqe_decompile_folder_test-" + std::to_string(pextool::current_pid()));
    fs::create_directories(dir);
    test_output_names();
    test_same_declared_name(program, dir / "declared");
    test_same_file_name(program, dir / "files");
    std::error_code ec;
    fs::remove_all(dir, ec);
    if (g_failures) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::puts("decompile folder tests ok");
    return 0;
}
