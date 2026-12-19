#pragma once
// settings_file.hpp - P3 (p3-engine-settings; SPEC CFG-1, ERR-12): the model config's "settings"
// block, the engine's own read of it.  The server validates the block before it spawns the engine
// (serve/server.py's qfn_settings_args, over tools/settings_schema.py) and hands the engine the config's
// PATH - --settings-file <config.json>: a path on argv is not the value (the settings are config-file
// only, CFG-1), and the engine reads ONLY the config's "settings"
// object - nothing else of the config but the top-level "parallel" the full_context_conversations
// sentinel resolves against.  The JSON reader is the tree's own (src/strata_fmt/sf_json.h, the minimal
// parser the .strata manifests read; engines/qfn's CMake puts the top tree's src/ on the include path
// the way the engine takes Saguaro's shared hip_compat layer from ../../include).
//
// An unknown or invalid key stops the engine (CFG-1: an unknown or invalid key stops the load, ERR-12) -
// the same stop the server's validation makes before the spawn, so a standalone run refuses what the
// server refuses.  The ONE exception: force_config is WITHDRAWN (Ken 12-17, p3-force UPDATE 1, D-041:
// over-allocation is reported, never forced) - a config that still names it gets ONE warning on stderr
// and is otherwise ignored (UPDATE 1 item 5); every other unknown key still stops.  The known keys are
// config/settings.toml's top-level entries (kSettingsKeys, the file's order) - since 1.4 P6 the COMPLETE
// file's (PLAN-p6-settings-complete): the five the struct maps are read into it; ignore_machine_profile
// and turbo are recognised and type-checked with their consumers landing later (CFG-6, DET-6); the rest
// are the server's and the setup's knobs (host, port, sampling, ...) - the server and the setup turn
// them, their shapes are the server's validation's before the spawn, and the engine recognises them and
// leaves them to their consumers, so a config the schema accepts never stops here on a key the schema
// knows.  A test pins the set against the schema file (serve/test_settings_load.py).
//
// The values are read and held; nothing consumes them yet - the P3 jobs after this one do (the plan at
// load and its over-allocation report, the memory modes).  Header-only, pure file reading - no GPU (the
// kv_ctx_guarantee.hpp pattern, unit-testable on a CPU: tests/core/settings_file_test.cpp).

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "strata/core/kernel_settings.hpp"   // settings-1311-env-to-toml: the kernel switches (Settings::switches)
#include "strata_fmt/sf_json.h"   // the tree's JSON reader (src/strata_fmt/sf_json.h)

namespace strata::core {

/// The settings the engine reads: the config's "settings" block's keys this tree consumes today, every
/// one at its schema default (config/settings.toml) when the config does not set it.
struct Settings {
    std::string memory_mode = "shared";     ///< MEM-11: "shared" | "dedicated"
    std::string oom_priority = "neutral";   ///< MEM-9: "engine_first" | "neutral" | "engine_last" - the engine's /proc/self/oom_score_adj posture (Linux; the consumer lands with p3-foreign-pressure)
    int64_t ram_cap_mib = 0;                ///< CTX-3: host RAM cap in MiB; 0 = no cap, as 1.3.10
    std::vector<int64_t> vram_cap_mib;      ///< MEM-10: per-GPU VRAM caps in MiB; 0 or absent = no cap, as 1.3.10
    int64_t full_context_conversations = 1; ///< CTX-3: G, the guarantee's conversation count; the "parallel"
                                            ///< sentinel (or an absent key) resolves to the config's
                                            ///< "parallel" - 1 when the config has none (the server's
                                            ///< --batch 1 default, qfn_engine.py's parallel_args)
    KernelSwitches switches;                ///< settings-1311-env-to-toml: the kernel switches 1.3.11's
                                            ///< env reads became (1.3.11's P40 kernels + the spec-pipe);
                                            ///< generate.cpp publishes them into strata/core/kernel_settings.hpp's
                                            ///< store for the kernel-side readers, and its batch pump reads
                                            ///< the spec-pipe family from here
};

/// The keys the engine knows: config/settings.toml's top-level entries (p2a).  The five Settings maps are
/// read into the struct; the rest are recognised, so a config the schema accepts never stops here on a
/// key the schema knows - their consumers land later (ignore_machine_profile: CFG-6, turbo: DET-6).
/// force_config is NOT among them: it is withdrawn (Ken 12-17, UPDATE 1, D-041) - a config naming it is
/// warned about once and ignored (load_settings_file), not refused.
inline constexpr const char* kSettingsKeys[] = {
    "memory_mode", "oom_priority", "ram_cap_mib", "vram_cap_mib",
    "full_context_conversations", "ignore_machine_profile", "turbo",
    // the complete file's (1.4 P6, PLAN-p6-settings-complete) - config/settings.toml's order: the
    // server's and the setup's knobs, recognised here and left to their consumers (the engine reads
    // none of them; the server validates every one before the spawn)
    "max_context", "parallel", "gpus", "backend", "layer_split", "user_args", "drafter", "drafting",
    "mtp", "vision", "session_saves", "idle_unload_s", "slot_save_path", "ram_budget_gib",
    "vram_reserve_mib", "vram_elastic", "mmap_experts", "host", "port", "allow", "api_key",
    "cors_origins", "open_browser", "tokenizer", "exit_on_fail", "mcp_servers", "mcp",
    "model_management", "load_by_name", "pin_model", "fit_max_tokens", "loop_guard", "priority",
    "priority_idle_s", "rank_ceiling", "turn_log", "sampling", "reasoning_effort", "thinking_budget",
    "aliases", "live_prices",
    // settings-1311-env-to-toml: 1.3.11's reads, converted - the kernel switches' names and the setup's
    // no_peer (config/settings.toml's converted section; the kernel readers take the switches from
    // strata/core/kernel_settings.hpp's store, which generate.cpp publishes from the loaded settings)
    "no_peer",
    "spec_pipe", "spec_pipe_rows", "spec_pipe_chain", "spec_pipe_gate", "spec_pipe_copy",
    "spec_pipe_copy_rows", "spec_pipe_adapt", "spec_pipe_rows_lo", "spec_pipe_gate_lo",
    "hc_p40", "qkv_packed", "p40_shgate", "attn_p40", "p40_expert", "router_p40", "router_p40_dry",
    "scores_p40", "topk_p40",
};

inline bool settings_key_known(const std::string& key) {
    for (const char* k : kSettingsKeys)
        if (key == k)
            return true;
    return false;
}

/// Read the config at `path` and load its "settings" block into `out` (the struct's defaults when the
/// config carries no block - a 1.3.10 config passes, and the sentinel resolves against the config's
/// "parallel" either way).  False + `error` naming the key and what is wrong on anything the schema
/// would refuse: a file that cannot be read, a config that is not an object or JSON, a "settings" that
/// is not a table, a key config/settings.toml does not name (CFG-1), or a value of the wrong type or
/// outside the schema's range - the one exception is the withdrawn force_config (UPDATE 1, D-041):
/// warned about once on stderr and ignored.  The first problem in key order stops; the server's
/// validation reports every one before the spawn.
inline bool load_settings_file(const std::string& path, Settings& out, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open the settings file " + path;
        return false;
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in.bad()) {
        error = "cannot read the settings file " + path;
        return false;
    }
    strata_fmt::JVal root;
    try {
        root = strata_fmt::json_parse(text);
    } catch (const std::exception& e) {
        error = path + ": not valid JSON: " + e.what();
        return false;
    }
    if (root.t != strata_fmt::JVal::OBJ) {
        error = path + ": expected a config object";
        return false;
    }
    // The config's "parallel" - what the sentinel resolves to.  Absent, false, a non-number or below 1:
    // 1, the one conversation the server's --batch 1 default gives (qfn_engine.py's parallel_args).
    int64_t parallel = 1;
    if (const strata_fmt::JVal* p = root.get("parallel");
        p != nullptr && p->t == strata_fmt::JVal::NUM && p->is_int && p->inum >= 1)
        parallel = p->inum;
    Settings s;
    s.full_context_conversations = parallel;   // the sentinel's answer: an absent key (or block) keeps it
    const strata_fmt::JVal* block = root.get("settings");
    if (block == nullptr || block->t == strata_fmt::JVal::NUL) {
        out = s;                               // no block: every default, as 1.3.10 (the server: valid)
        return true;
    }
    if (block->t != strata_fmt::JVal::OBJ) {
        error = "settings: expected a settings table";
        return false;
    }
    for (const auto& [key, value] : block->o) {   // std::map: the keys in order; the first problem stops
        if (key == "force_config") {
            // UPDATE 1 (Ken 12-17, D-041): force_config is WITHDRAWN - over-allocation is reported, never
            // forced.  An old config naming it gets ONE warning and is otherwise ignored (UPDATE 1 item 5);
            // its value is not even read (the key is gone, whatever it says).  Every other unknown key
            // still stops the load (CFG-1).
            std::fprintf(stderr, "saguaro settings: note: \"settings.force_config\" is gone - force_config is "
                                 "withdrawn (Ken 12-17, UPDATE 1, D-041): over-allocation is reported, never "
                                 "forced; the key is ignored\n");
            continue;
        }
        if (!settings_key_known(key)) {
            error = "settings." + key + ": unknown setting - not in config/settings.toml "
                    "(CFG-1: an unknown key stops the load)";
            return false;
        }
        if (key == "memory_mode") {
            if (value.t != strata_fmt::JVal::STR) {
                error = "settings.memory_mode: expected a string";
                return false;
            }
            if (value.s != "shared" && value.s != "dedicated") {
                error = "settings.memory_mode: expected \"shared\" or \"dedicated\", got \"" + value.s + "\"";
                return false;
            }
            s.memory_mode = value.s;
        } else if (key == "oom_priority") {
            if (value.t != strata_fmt::JVal::STR) {
                error = "settings.oom_priority: expected a string";
                return false;
            }
            if (value.s != "engine_first" && value.s != "neutral" && value.s != "engine_last") {
                error = "settings.oom_priority: expected \"engine_first\", \"neutral\" or \"engine_last\", got \"" +
                        value.s + "\"";
                return false;
            }
            s.oom_priority = value.s;
        } else if (key == "ram_cap_mib") {
            if (value.t != strata_fmt::JVal::NUM || !value.is_int || value.inum < 0) {
                error = "settings.ram_cap_mib: expected an integer of at least 0";
                return false;
            }
            s.ram_cap_mib = value.inum;
        } else if (key == "vram_cap_mib") {
            if (value.t != strata_fmt::JVal::ARR) {
                error = "settings.vram_cap_mib: expected an array";
                return false;
            }
            for (const auto& item : value.a) {
                if (item.t != strata_fmt::JVal::NUM || !item.is_int || item.inum < 0) {
                    error = "settings.vram_cap_mib: expected an array of integers of at least 0";
                    return false;
                }
                s.vram_cap_mib.push_back(item.inum);
            }
        } else if (key == "full_context_conversations") {
            if (value.t == strata_fmt::JVal::STR && value.s == "parallel")
                continue;                      // the sentinel: the config's parallel, already in s
            if (value.t != strata_fmt::JVal::NUM || !value.is_int || value.inum < 0) {
                error = "settings.full_context_conversations: expected an integer of at least 0 or \"parallel\"";
                return false;
            }
            s.full_context_conversations = value.inum;
        } else if (key == "ignore_machine_profile") {
            // Recognised, not read yet (CFG-6's consumer lands later): the shape is checked, so a
            // wrong-typed value is a stop here rather than a surprise where the key is consumed.
            if (value.t != strata_fmt::JVal::BOOL) {
                error = "settings.ignore_machine_profile: expected a bool";
                return false;
            }
        } else if (key == "turbo") {
            // Recognised, not read yet (DET-6's consumer lands later); the table's fields are the
            // schema's and the server's validation's, the engine's shallow check stops a wrong shape.
            if (value.t != strata_fmt::JVal::OBJ) {
                error = "settings.turbo: expected a table";
                return false;
            }
        } else if (key == "no_peer") {
            // settings-1311-env-to-toml: the setup's key (saguaro.py's peer-tier decision reads it);
            // recognised here so a config naming it never stops the engine (CFG-1), the shape checked,
            // the value left to its consumer.
            if (value.t != strata_fmt::JVal::BOOL) {
                error = "settings.no_peer: expected a bool";
                return false;
            }
        } else if (key == "spec_pipe" || key == "p40_shgate" || key == "attn_p40" || key == "p40_expert" ||
                   key == "router_p40_dry" || key == "scores_p40" || key == "topk_p40") {
            // settings-1311-env-to-toml: the on/off kernel switches (1.3.11's SAGUARO_* reads whose
            // "0" answered off; the schema's defaults are on, the env-unset behaviour).
            if (value.t != strata_fmt::JVal::BOOL) {
                error = "settings." + key + ": expected a bool";
                return false;
            }
            if (key == "spec_pipe") s.switches.spec_pipe = value.b;
            else if (key == "p40_shgate") s.switches.p40_shgate = value.b;
            else if (key == "attn_p40") s.switches.attn_p40 = value.b;
            else if (key == "p40_expert") s.switches.p40_expert = value.b;
            else if (key == "router_p40_dry") s.switches.router_p40_dry = value.b;
            else if (key == "scores_p40") s.switches.scores_p40 = value.b;
            else s.switches.topk_p40 = value.b;
        } else if (key == "spec_pipe_rows" || key == "spec_pipe_copy_rows" || key == "spec_pipe_rows_lo") {
            // the schema's range is the engine's clamp's bounds (kVerifyMaxT = 8); generate.cpp still
            // clamps, so a value at the bound needs no second story
            if (value.t != strata_fmt::JVal::NUM || !value.is_int || value.inum < 2 || value.inum > 8) {
                error = "settings." + key + ": expected an integer of 2..8";
                return false;
            }
            if (key == "spec_pipe_rows") s.switches.spec_pipe_rows = value.inum;
            else if (key == "spec_pipe_copy_rows") s.switches.spec_pipe_copy_rows = value.inum;
            else s.switches.spec_pipe_rows_lo = value.inum;
        } else if (key == "spec_pipe_chain") {
            if (value.t != strata_fmt::JVal::NUM || !value.is_int || value.inum < 1 || value.inum > 7) {
                error = "settings.spec_pipe_chain: expected an integer of 1..7";
                return false;
            }
            s.switches.spec_pipe_chain = value.inum;
        } else if (key == "spec_pipe_copy") {
            if (value.t != strata_fmt::JVal::NUM || !value.is_int || value.inum < 0) {
                error = "settings.spec_pipe_copy: expected an integer of at least 0";
                return false;
            }
            s.switches.spec_pipe_copy = value.inum;
        } else if (key == "spec_pipe_gate" || key == "spec_pipe_adapt" || key == "spec_pipe_gate_lo") {
            if (value.t != strata_fmt::JVal::NUM) {
                error = "settings." + key + ": expected a number";
                return false;
            }
            const double v = value.f();
            if (key != "spec_pipe_gate" && v < 0.0) {   // adapt and gate_lo: 0 is the documented floor
                error = "settings." + key + ": expected a number of at least 0";
                return false;
            }
            if (key == "spec_pipe_gate") s.switches.spec_pipe_gate = v;
            else if (key == "spec_pipe_adapt") s.switches.spec_pipe_adapt = v;
            else s.switches.spec_pipe_gate_lo = v;
        } else if (key == "router_p40") {
            if (value.t != strata_fmt::JVal::NUM || !value.is_int || value.inum < 0 || value.inum > 16) {
                error = "settings.router_p40: expected an integer of 0..16 (0: off, 8: eight warps, 16: sixteen)";
                return false;
            }
            s.switches.router_p40 = value.inum;
        } else if (key == "hc_p40" || key == "qkv_packed") {
            // the three-valued pair: the env's unset (auto) / "0" (off) / anything else (forced on)
            if (value.t != strata_fmt::JVal::STR) {
                error = "settings." + key + ": expected a string";
                return false;
            }
            if (value.s != "auto" && value.s != "on" && value.s != "off") {
                error = "settings." + key + ": expected \"auto\", \"on\" or \"off\", got \"" + value.s + "\"";
                return false;
            }
            if (key == "hc_p40") s.switches.hc_p40 = value.s;
            else s.switches.qkv_packed = value.s;
        }
    }
    out = s;
    return true;
}

}  // namespace strata::core