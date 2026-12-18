// settings_file_test.cpp - the settings-file reader (strata/core/settings_file.hpp; P3, p3-engine-settings;
// CFG-1, CTX-7, ERR-12): the config's "settings" block - a valid block read into the struct, an unknown
// key stopping (CFG-1), a wrong type or range stopping with the key named, the "parallel" sentinel
// resolving against the config's "parallel" (absent, false, a non-number or below 1: 1, the server's
// --batch 1 default), the recognised-not-read pair (ignore_machine_profile CFG-6, turbo DET-6) neither
// stopping a valid config nor accepting a wrong shape, the refusals (a file that cannot be read, a
// config that is not an object or JSON, a "settings" that is not a table), and p3-force's (CTX-7)
// config-file-only rule: force_config comes from the file and nothing else - with the plausible env
// spellings set, the env sets nothing.  Synthetic configs only -
// no model, no GPU (the route_window_test pattern, header-only CPU).
//
//     ctest -R settings_file_test
//     (or standalone: g++ -std=c++17 -Wall -Wextra -I include -I ../../src tests/core/settings_file_test.cpp -o settings_file_test)

#include "strata/core/settings_file.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using strata::core::load_settings_file;
using strata::core::settings_key_known;
using strata::core::Settings;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {

std::filesystem::path dir;
int serial = 0;

// One synthetic config under the test's temp folder (TMPDIR honoured; the folder is removed at the end).
std::string write_config(const std::string& json) {
    const std::string path = (dir / ("config" + std::to_string(++serial) + ".json")).string();
    std::ofstream out(path, std::ios::binary);
    out << json;
    return path;
}

// A config the reader must refuse, the error naming `want` (the key, or what is wrong with the file).
void refuses(const std::string& json, const std::string& want) {
    const std::string path = write_config(json);
    Settings s;
    std::string error;
    if (load_settings_file(path, s, error)) {
        std::printf("FAIL: accepted, wanted a refusal naming %s: %s\n", want.c_str(), json.c_str());
        ++fails;
        return;
    }
    if (error.find(want) == std::string::npos) {
        std::printf("FAIL: the error lacks %s: %s\n", want.c_str(), error.c_str());
        ++fails;
    }
}

// A config the reader must accept, loaded into `s` (the error stays empty).
void accepts(const std::string& json, Settings& s) {
    const std::string path = write_config(json);
    std::string error;
    if (!load_settings_file(path, s, error)) {
        std::printf("FAIL: refused, wanted it accepted: %s (%s)\n", json.c_str(), error.c_str());
        ++fails;
    }
}

// M2 (REVIEW-RESULT): setenv/unsetenv are POSIX-only - an MSVC build of this CMake target would not compile
// the env block below with them.  The repo's own pattern (file_expert_source_test.cpp's set_env) guards
// Windows with _putenv_s; a null value removes the name.
void set_env(const char* name, const char* value) {
#if defined(_WIN32)
    _putenv_s(name, value != nullptr ? value : "");
#else
    if (value != nullptr) setenv(name, value, 1);
    else unsetenv(name);
#endif
}

}  // namespace

int main() {
    dir = std::filesystem::temp_directory_path() / "strata_settings_file_test";
    std::filesystem::create_directories(dir);

    // the known set: config/settings.toml's top-level entries and nothing else (a test in
    // serve/test_settings_load.py pins the set against the schema file itself)
    for (const char* k : {"force_config", "memory_mode", "ram_cap_mib", "vram_cap_mib",
                          "full_context_conversations", "ignore_machine_profile", "turbo"})
        CHECK(settings_key_known(k));
    CHECK(!settings_key_known("force"));
    CHECK(!settings_key_known("FORCE_CONFIG"));
    CHECK(!settings_key_known(""));

    // a valid block: every mapped key read, the recognised pair neither stopping it nor read into the struct
    {
        Settings s;
        accepts(R"({
            "parallel": 4,
            "settings": {
                "force_config": true,
                "memory_mode": "dedicated",
                "ram_cap_mib": 16384,
                "vram_cap_mib": [8192, 0, 4096],
                "full_context_conversations": 2,
                "ignore_machine_profile": true,
                "turbo": {"available": true, "level": {"drop": 3, "skip": "ssd"}}
            }
        })", s);
        CHECK(s.force_config);
        CHECK(s.memory_mode == "dedicated");
        CHECK(s.ram_cap_mib == 16384);
        CHECK(s.vram_cap_mib.size() == 3 && s.vram_cap_mib[0] == 8192 && s.vram_cap_mib[1] == 0 &&
              s.vram_cap_mib[2] == 4096);
        CHECK(s.full_context_conversations == 2);
    }

    // the defaults: no block at all (a 1.3.10 config), an empty block, a null block - and the sentinel's
    // answer the config's "parallel" either way
    {
        Settings s;
        accepts(R"({"parallel": 4})", s);
        CHECK(!s.force_config && s.memory_mode == "shared" && s.ram_cap_mib == 0 && s.vram_cap_mib.empty());
        CHECK(s.full_context_conversations == 4);
        accepts(R"({"settings": {}})", s = Settings{});
        CHECK(s.full_context_conversations == 1);          // no "parallel" in the config: the one conversation
        accepts(R"({"settings": null, "parallel": 2})", s = Settings{});
        CHECK(s.full_context_conversations == 2 && !s.force_config && s.memory_mode == "shared");
        accepts(R"({"settings": {"memory_mode": "shared"}})", s = Settings{});
        CHECK(s.memory_mode == "shared" && s.ram_cap_mib == 0);
    }

    // the sentinel: "parallel" (explicit, or the key absent) resolves to the config's "parallel"; an
    // explicit count wins over it; 0 is in the schema's range and stays 0
    {
        Settings s;
        accepts(R"({"parallel": 4, "settings": {"full_context_conversations": "parallel"}})", s);
        CHECK(s.full_context_conversations == 4);
        accepts(R"({"settings": {"full_context_conversations": "parallel"}})", s = Settings{});
        CHECK(s.full_context_conversations == 1);
        accepts(R"({"parallel": 4, "settings": {"full_context_conversations": 0}})", s = Settings{});
        CHECK(s.full_context_conversations == 0);
    }

    // "parallel" the config cannot use reads as the one conversation: absent, false, a non-number, below 1
    for (const char* p : {R"({"parallel": false})", R"({"parallel": "4"})", R"({"parallel": 0})",
                          R"({"parallel": -2})", R"({"parallel": 1.5})", R"({"parallel": null})"}) {
        Settings s;
        accepts(p, s = Settings{});
        CHECK(s.full_context_conversations == 1);
    }

    // an unknown key stops (CFG-1), the error naming the key and the rule
    refuses(R"({"settings": {"force_confug": true}})", "settings.force_confug");
    refuses(R"({"settings": {"force_confug": true}})", "CFG-1");
    refuses(R"({"settings": {"memory_mode": "shared", "bogus": 1}})", "settings.bogus");

    // a wrong type or range stops, the error naming the key (the schema's types and ranges, per key)
    refuses(R"({"settings": {"force_config": "yes"}})", "settings.force_config");
    refuses(R"({"settings": {"force_config": 1}})", "settings.force_config");
    refuses(R"({"settings": {"memory_mode": 5}})", "settings.memory_mode");
    refuses(R"({"settings": {"memory_mode": "other"}})", "settings.memory_mode");
    refuses(R"({"settings": {"ram_cap_mib": -1}})", "settings.ram_cap_mib");
    refuses(R"({"settings": {"ram_cap_mib": 1.5}})", "settings.ram_cap_mib");
    refuses(R"({"settings": {"ram_cap_mib": "4"}})", "settings.ram_cap_mib");
    refuses(R"({"settings": {"vram_cap_mib": 5}})", "settings.vram_cap_mib");
    refuses(R"({"settings": {"vram_cap_mib": [1, "x"]}})", "settings.vram_cap_mib");
    refuses(R"({"settings": {"vram_cap_mib": [-1]}})", "settings.vram_cap_mib");
    refuses(R"({"settings": {"full_context_conversations": "x"}})", "settings.full_context_conversations");
    refuses(R"({"settings": {"full_context_conversations": -1}})", "settings.full_context_conversations");
    refuses(R"({"settings": {"full_context_conversations": 1.5}})", "settings.full_context_conversations");
    refuses(R"({"settings": {"ignore_machine_profile": "true"}})", "settings.ignore_machine_profile");
    refuses(R"({"settings": {"turbo": 5}})", "settings.turbo");

    // p3-force (CTX-7): force_config comes only from the config file - never env, never the command line.
    // The reader's only input is the file's path: with the plausible env spellings set, a config without the
    // key keeps the schema's default (false), a config that says false stays false, and a config that says
    // true carries the FILE's value.  (The other two layers: the tree-wide ban on new SAGUARO_* env reads -
    // config/env_reads_allow.txt, tools/check_env_ban.py - and the engine's argv parser, which has no force
    // flag: generate.cpp reads the block from --settings-file's path and nowhere else; the server's
    // path-only argv is pinned by serve/test_settings_load.py.)
    {
        for (const char* name : {"SAGUARO_FORCE_CONFIG", "SAGUARO_FORCE", "SAGUARO_SETTINGS_FORCE_CONFIG"})
            set_env(name, "1");
        Settings s;
        accepts(R"({"parallel": 2})", s = Settings{});
        CHECK(!s.force_config);                       // env cannot set it: the default stands
        accepts(R"({"settings": {"force_config": false}})", s = Settings{});
        CHECK(!s.force_config);                       // the file's false stands
        accepts(R"({"settings": {"force_config": true}})", s = Settings{});
        CHECK(s.force_config);                        // the file's true - and the file alone
        for (const char* name : {"SAGUARO_FORCE_CONFIG", "SAGUARO_FORCE", "SAGUARO_SETTINGS_FORCE_CONFIG"})
            set_env(name, nullptr);                   // remove (M2: the guarded helper, not bare ::unsetenv)
    }

    // the file itself: not a config object, not JSON, a "settings" that is not a table, no such file
    refuses("[1, 2]", "expected a config object");
    refuses(R"({"settings":)", "not valid JSON");
    refuses(R"({"settings": 5})", "expected a settings table");
    refuses(R"({"settings": ["shared"]})", "expected a settings table");
    {
        Settings s;
        std::string error;
        const std::string missing = (dir / "no_such_config.json").string();
        CHECK(!load_settings_file(missing, s, error));
        CHECK(error.find("cannot open") != std::string::npos);
    }

    std::filesystem::remove_all(dir);
    if (fails == 0) std::printf("settings_file_test: ok\n");
    return fails == 0 ? 0 : 1;
}