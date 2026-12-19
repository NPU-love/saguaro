// settings_file_test.cpp - the settings-file reader (strata/core/settings_file.hpp; P3, p3-engine-settings;
// CFG-1, ERR-12): the config's "settings" block - a valid block read into the struct, an unknown
// key stopping (CFG-1), a wrong type or range stopping with the key named, the "parallel" sentinel
// resolving against the config's "parallel" (absent, false, a non-number or below 1: 1, the server's
// --batch 1 default), the recognised-not-read pair (ignore_machine_profile CFG-6, turbo DET-6) neither
// stopping a valid config nor accepting a wrong shape, the refusals (a file that cannot be read, a
// config that is not an object or JSON, a "settings" that is not a table), and p3-force UPDATE 1's
// (Ken 12-17, D-041) withdrawn-key rule: a config still naming force_config is accepted - the key is
// warned about once on stderr and otherwise ignored, whatever its value.  Synthetic configs only -
// no model, no GPU (the route_window_test pattern, header-only CPU).
//
//     ctest -R settings_file_test
//     (or standalone: g++ -std=c++17 -Wall -Wextra -I include -I ../../src tests/core/settings_file_test.cpp -o settings_file_test)

#include "strata/core/settings_file.hpp"

#include <cstdio>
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

}  // namespace

int main() {
    dir = std::filesystem::temp_directory_path() / "strata_settings_file_test";
    std::filesystem::create_directories(dir);

    // the known set: config/settings.toml's top-level entries and nothing else - since 1.4 P6 the
    // COMPLETE file's (a test in serve/test_settings_load.py pins the set against the schema file
    // itself): the engine's mapped and recognised keys, and the server's and the setup's knobs among
    // them (host, port, sampling, ... - the engine recognises them and leaves them to their consumers);
    // force_config is NOT in it - the key is withdrawn (UPDATE 1, D-041), warned about and ignored,
    // never known
    for (const char* k : {"memory_mode", "oom_priority", "ram_cap_mib", "vram_cap_mib",
                          "full_context_conversations", "ignore_machine_profile", "turbo",
                          "host", "port", "sampling", "vision", "max_context",
                          "no_peer"})
        CHECK(settings_key_known(k));
    CHECK(!settings_key_known("force_config"));
    CHECK(!settings_key_known("force"));
    CHECK(!settings_key_known("FORCE_CONFIG"));
    CHECK(!settings_key_known(""));

    // a valid block: every mapped key read, the recognised pair neither stopping it nor read into the struct
    {
        Settings s;
        accepts(R"({
            "parallel": 4,
            "settings": {
                "memory_mode": "dedicated",
                "oom_priority": "engine_last",
                "ram_cap_mib": 16384,
                "vram_cap_mib": [8192, 0, 4096],
                "full_context_conversations": 2,
                "ignore_machine_profile": true,
                "turbo": {"available": true, "level": {"drop": 3, "skip": "ssd"}}
            }
        })", s);
        CHECK(s.memory_mode == "dedicated");
        CHECK(s.oom_priority == "engine_last");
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
        CHECK(s.memory_mode == "shared" && s.ram_cap_mib == 0 && s.vram_cap_mib.empty());
        CHECK(s.oom_priority == "neutral");   // MEM-9: today's posture is the default
        CHECK(s.full_context_conversations == 4);
        accepts(R"({"settings": {}})", s = Settings{});
        CHECK(s.full_context_conversations == 1);          // no "parallel" in the config: the one conversation
        accepts(R"({"settings": null, "parallel": 2})", s = Settings{});
        CHECK(s.full_context_conversations == 2 && s.memory_mode == "shared");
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
    refuses(R"({"settings": {"memory_mode": 5}})", "settings.memory_mode");
    refuses(R"({"settings": {"memory_mode": "other"}})", "settings.memory_mode");
    refuses(R"({"settings": {"oom_priority": 5}})", "settings.oom_priority");
    refuses(R"({"settings": {"oom_priority": "engine-middle"}})", "settings.oom_priority");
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

    // p3-force UPDATE 1 (Ken 12-17, D-041): force_config is WITHDRAWN - an old config naming it is
    // accepted: the reader warns about the key once on stderr and otherwise ignores it, whatever its value
    // (UPDATE 1 item 5: one warning, otherwise ignored).  The warning itself goes to stderr; what this
    // pins is the acceptance and the defaults standing - the key sets nothing.
    {
        Settings s;
        accepts(R"({"settings": {"force_config": true, "memory_mode": "dedicated"}})", s = Settings{});
        CHECK(s.memory_mode == "dedicated");               // the block's other keys still read
        accepts(R"({"settings": {"force_config": false}})", s = Settings{});
        CHECK(s.memory_mode == "shared" && s.ram_cap_mib == 0);   // ignored, defaults stand
        accepts(R"({"settings": {"force_config": "yes"}})", s = Settings{});   // not even type-checked
        CHECK(s.memory_mode == "shared");
        accepts(R"({"settings": {"force_config": 1}})", s = Settings{});
        CHECK(s.memory_mode == "shared");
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