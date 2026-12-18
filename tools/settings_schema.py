"""tools/settings_schema.py - the user-settings schema and its validator (PLAN-p2a item 2; SPEC CFG-1).

config/settings.toml is the schema: one entry per user setting, each with its type, default, range, the
rule id it serves and a one-line doc (item 1).  This module loads that schema and validates a model
config's "settings" block against it - the validator setup and server use (a plain stdlib module, no
serve/ or engine import, on the tools/ path both already carry: serve/server.py's insert, saguaro.py's and
setup.py's):

  * every unknown key is reported - a key the schema does not name, at any depth, with its dotted path;
  * type and range errors are reported with the key's path and the rule id the schema gives it;
  * no key is ever silently dropped: validate() reports every key it cannot accept, and resolve()
    refuses (SettingsError, carrying the problems) rather than resolving settings it did not validate.

The stop is the caller's (P3: config validity at load stops, setup offers the suggestion - CFG-1,
ERR-12); this module is the report.  No key seeded here may come from env (the schema's env markers): a
new setting goes to config/settings.toml, never to a SAGUARO_* env read (item 3's ban,
tools/check_env_ban.py).  WITHDRAWN keys (REMOVED_KEYS - force_config, Ken 12-17 p3-force UPDATE 1,
D-041: over-allocation is reported, never forced) are not refused: validate() does not report them and
resolve() drops them, so an old config naming one is otherwise ignored (UPDATE 1 item 5 - the engine's
reader warns about it once at load, settings_file.hpp).

Since 1.4 P6 (PLAN-p6-settings-complete) the file is COMPLETE - every user-facing knob the server and the
setup take today (the CLI flags of serve/server.py and saguaro.py, the config JSON keys) has its key here,
and each entry names the old flag / config key it replaces (`replaces`): the old form keeps working, is
mapped to the key (deprecated_forms / deprecation_note below, wired into both entry points as the one
start line), and the docs table (docs/SETTINGS.md, tools/gen_settings_doc.py) is generated from the file.
Three entry additions came with that, each backwards compatible:
  * `replaces` - the old flag ("--port") / config JSON key ("gpu") the key replaces (a non-empty list);
  * `free = true` - a table whose subtables are the user's own (mcp_servers: any server name, Claude
    Desktop's shape): its keys are accepted as they are, never reported unknown;
  * `type` as a LIST of scalar types - a value of any one of them is valid (reasoning_effort: DeepSeek's
    1..100 budget or a named effort; the vision entry's "gpu": true/false or a card number);
and a table's FIELD may omit its `default` - an absent field stays absent (sampling's fields: a request
leaves them out and decides; vision's files: the setup writes them).  A top-level key still always carries
its default (the pin below): an absent user setting resolves to a value, as 1.3.10 behaviour.

Needs Python 3.11+ (tomllib).  CPU only, no engine, no GPU:

    python3 tools/settings_schema.py <config.json> ...   # a config's settings block; exit 1 on problems

    from settings_schema import load_schema, validate, validate_config, resolve
    validate({"memory_mode": "dedicated"})                       # []
    validate_config(json.loads(Path(cfg).read_text()))           # the config's "settings" block
    resolve({"memory_mode": "dedicated"})                        # the effective settings, defaults filled
    deprecation_note(sys.argv, cfg)                               # the ONE start line for old forms in use
"""
from __future__ import annotations

import argparse
import json
import sys
import tomllib
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[1]
SCHEMA_PATH = ROOT / "config" / "settings.toml"

TYPES = ("bool", "int", "float", "string", "table", "array")
SCALARS = ("bool", "int", "float", "string")
ITEM_TYPES = ("bool", "int", "float", "string")
# the fields a [settings.x] entry holds itself; any other key inside it is a subtable (a field of it)
ENTRY_FIELDS = frozenset({"type", "default", "min", "max", "choices", "sentinel", "item_type", "env", "rule",
                          "doc", "replaces", "free"})

# Keys WITHDRAWN from the schema (Ken 12-17, p3-force UPDATE 1, D-041): force_config is gone -
# over-allocation is reported, never forced.  A config still naming one is not refused (UPDATE 1 item 5):
# validate() does not report it and resolve() drops it - an old config naming it gets one warning (the
# engine's reader, settings_file.hpp, warns at load) and is otherwise ignored.
REMOVED_KEYS = frozenset({"force_config"})

_NO_DEFAULT = object()


class Problem(NamedTuple):
    """One report: the key's dotted path from the settings root, what is wrong with it (unknown | type |
    range | value), the rule id the schema gives the key (None for an unknown key - it serves none), and
    the message."""

    key: str
    kind: str
    rule: str | None
    message: str

    def __str__(self) -> str:
        return f"{self.key}: {self.message}" + (f"  [{self.rule}]" if self.rule else "")


class SettingsError(ValueError):
    """resolve() on settings that do not pass validate(): the problems, every one reported, none dropped."""

    def __init__(self, problems):
        self.problems = list(problems)
        super().__init__("invalid settings: " + "; ".join(str(p) for p in self.problems))


def _tn(value) -> str:
    return type(value).__name__


def load_schema(path=None) -> dict:
    """The schema file as a tree: {key: entry}, an entry's subtables under "fields" (empty for a leaf).
    Raises ValueError on a schema file that is not one: a wrong version, an entry without its type /
    rule / doc (a leaf also without its default), an unknown type, an inverted range, a table with a
    default of its own (a table's default is assembled from its fields')."""
    path = Path(path) if path is not None else SCHEMA_PATH
    try:
        data = tomllib.loads(path.read_text(encoding="utf-8"))
    except (OSError, tomllib.TOMLDecodeError) as e:
        raise ValueError(f"{path}: cannot read the settings schema: {e}") from e
    where = str(path.relative_to(ROOT)) if path.is_relative_to(ROOT) else str(path)
    version = data.get("schema")
    if version != 1:
        raise ValueError(f"{where}: unsupported settings schema version {version!r} (this validator reads schema = 1)")
    unexpected = sorted(set(data) - {"schema", "settings"})
    if unexpected:
        raise ValueError(f"{where}: unexpected top-level tables {unexpected} (expected 'settings')")
    root = data.get("settings")
    if not isinstance(root, dict):
        raise ValueError(f"{where}: no [settings] table")
    return {name: _entry(name, table, where) for name, table in sorted(root.items())}


def _type_of(name, own, where):
    """An entry's type: one of TYPES, or a list of scalar types (a union - any one of them is valid)."""
    t = own.get("type")
    if isinstance(t, list):
        if (not t or not all(isinstance(m, str) and m in SCALARS for m in t)
                or len(set(t)) != len(t)):
            raise ValueError(f"{where}: settings key {name!r}: type {t!r} - a union must be a non-empty list "
                             f"of distinct scalar types (one of {', '.join(SCALARS)})")
        return t
    if t not in TYPES:
        raise ValueError(f"{where}: settings key {name!r}: type {t!r} (one of {', '.join(TYPES)}, "
                         "or a list of scalar types)")
    return t


def _entry(name, table, where, top=True) -> dict:
    """One [settings.x] (or deeper) entry: its own fields checked, its subtables parsed.  A top-level leaf
    must carry its default (an absent user setting resolves to a value); a table's field may omit it (an
    absent field stays absent - the caller's own default applies)."""
    if not isinstance(table, dict):
        raise ValueError(f"{where}: settings key {name!r}: expected a table")
    own = {k: v for k, v in table.items() if k in ENTRY_FIELDS}
    children = {k: v for k, v in table.items() if k not in ENTRY_FIELDS}
    t = _type_of(name, own, where)
    union = isinstance(t, list)
    rule, doc = own.get("rule"), own.get("doc")
    if not isinstance(rule, str) or not rule.strip():
        raise ValueError(f"{where}: settings key {name!r}: no rule id (the spec rule the key serves)")
    if not isinstance(doc, str) or not doc.strip() or "\n" in doc.strip():
        raise ValueError(f"{where}: settings key {name!r}: doc must be a one-line string")
    env = own.get("env", False)
    if not isinstance(env, bool):
        raise ValueError(f"{where}: settings key {name!r}: env must be true or false")
    replaces = own.get("replaces")
    if replaces is not None and (not isinstance(replaces, list) or not replaces
                                 or not all(isinstance(r, str) and r.strip() for r in replaces)):
        raise ValueError(f"{where}: settings key {name!r}: replaces must be a non-empty list of the old "
                         "flags / config keys it replaces (\"--port\", \"gpu\")")
    free = own.get("free", False)
    if not isinstance(free, bool):
        raise ValueError(f"{where}: settings key {name!r}: free must be true or false")
    out = dict(own, env=env, fields={})
    if free:
        if union or t != "table":
            raise ValueError(f"{where}: settings key {name!r}: free belongs to a table")
        if children:
            raise ValueError(f"{where}: settings key {name!r}: a free table's subtables are the user's own - "
                             f"they are not schema entries; found {sorted(children)}")
        if "default" in own:
            raise ValueError(f"{where}: settings key {name!r}: a table has no default of its own "
                             "(its default is assembled from its fields')")
        out["free"] = True
        return out
    if t == "table":
        if "default" in own:
            raise ValueError(f"{where}: settings key {name!r}: a table has no default of its own "
                             "(its default is assembled from its fields')")
        for sub, subtable in children.items():
            if not isinstance(subtable, dict):
                raise ValueError(f"{where}: settings key {name!r}: subtable {sub!r} is not a table")
            out["fields"][sub] = _entry(f"{name}.{sub}", subtable, where, top=False)
        return out
    if children:
        raise ValueError(f"{where}: settings key {name!r} (type {t}) takes no subtables; found "
                         f"{sorted(children)} - make it a table")
    if top and "default" not in own:
        raise ValueError(f"{where}: settings key {name!r}: no default (the value an absent key resolves to)")
    lo, hi = own.get("min"), own.get("max")
    for bound in (lo, hi):
        if bound is not None and (isinstance(bound, bool) or not isinstance(bound, (int, float))):
            raise ValueError(f"{where}: settings key {name!r}: min/max must be numbers")
    if isinstance(lo, (int, float)) and isinstance(hi, (int, float)) and hi < lo:
        raise ValueError(f"{where}: settings key {name!r}: max {hi} is below min {lo}")
    members = t if union else (t,)
    if union and (lo is not None or hi is not None) and not any(m in ("int", "float") for m in members):
        raise ValueError(f"{where}: settings key {name!r}: min/max belong to an int or float")
    choices = own.get("choices")
    if choices is not None:
        if not isinstance(choices, list) or not choices or not all(isinstance(c, str) for c in choices):
            raise ValueError(f"{where}: settings key {name!r}: choices must be a non-empty list of strings")
        if union and "string" not in members:
            raise ValueError(f"{where}: settings key {name!r}: choices belong to a string")
    sentinel = own.get("sentinel")
    if sentinel is not None and not isinstance(sentinel, str):
        raise ValueError(f"{where}: settings key {name!r}: sentinel must be a string")
    if union:
        if "item_type" in own:
            raise ValueError(f"{where}: settings key {name!r}: item_type belongs to an array")
        return out
    if t == "array":
        if own.get("item_type") not in ITEM_TYPES:
            raise ValueError(f"{where}: settings key {name!r}: an array needs item_type "
                             f"(one of {', '.join(ITEM_TYPES)})")
    elif "item_type" in own:
        raise ValueError(f"{where}: settings key {name!r}: item_type belongs to an array")
    return out


def removed_keys_found(settings) -> list:
    """The withdrawn keys (REMOVED_KEYS) a settings dict still names, sorted - for a caller that wants to
    warn about them (UPDATE 1 item 5: one warning, otherwise ignored; the engine's reader warns at load,
    settings_file.hpp).  Not a problem and never a refusal: validate() skips them."""
    if not isinstance(settings, dict):
        return []
    return sorted(k for k in settings if k in REMOVED_KEYS)


def validate(settings, schema=None, prefix="") -> list:
    """Every problem in a settings dict against the schema, in key order: unknown keys, type errors,
    range errors (min/max, and an array's item bounds) and value errors (choices, a sentinel mismatch).
    Nothing is dropped and nothing is changed: a key the schema does not name is reported, and so is a
    key whose value it cannot take.  The withdrawn keys (REMOVED_KEYS) are the one exception - they are
    neither reported nor checked (UPDATE 1 item 5: ignored; resolve() drops them).  An empty dict is
    valid; a non-dict is one type problem."""
    schema = load_schema() if schema is None else schema
    if not isinstance(settings, dict):
        return [Problem(prefix or "<settings>", "type", None,
                        f"expected a settings table, got {_tn(settings)}")]
    problems = []
    for key in sorted(settings):
        if key in REMOVED_KEYS:
            continue                      # withdrawn: ignored, not reported (UPDATE 1 item 5)
        spec = schema.get(key)
        if spec is None:
            problems.append(Problem(f"{prefix}{key}", "unknown", None,
                                    "unknown setting - not in config/settings.toml "
                                    "(CFG-1: an unknown key stops the load)"))
        else:
            _check(f"{prefix}{key}", spec, settings[key], problems)
    return problems


def _check(path, spec, value, problems):
    t = spec["type"]
    sentinel = spec.get("sentinel")
    if sentinel is not None and isinstance(value, str):
        if value == sentinel:
            return
        expected = " or ".join(_member_desc(m, spec) for m in t) if isinstance(t, list) else t
        problems.append(Problem(path, "value", spec["rule"],
                                f"expected {expected} or the sentinel {sentinel!r}, got {value!r}"))
        return
    if isinstance(t, list):
        # a union: the value is valid when any one of the scalar types takes it (its range / choices with it)
        if any(_matches(m, value, spec.get("min"), spec.get("max"), spec.get("choices")) for m in t):
            return
        expected = " or ".join(_member_desc(m, spec) for m in t)
        problems.append(Problem(path, "type", spec["rule"], f"expected {expected}, got {_tn(value)}"))
        return
    if t == "table":
        if not isinstance(value, dict):
            problems.append(Problem(path, "type", spec["rule"], f"expected a table, got {_tn(value)}"))
            return
        if spec.get("free"):
            return                      # the subtables are the user's own (mcp_servers): never unknown, never checked
        for sub in sorted(value):
            field = spec["fields"].get(sub)
            if field is None:
                problems.append(Problem(f"{path}.{sub}", "unknown", None,
                                        "unknown setting - not in config/settings.toml "
                                        "(CFG-1: an unknown key stops the load)"))
            else:
                _check(f"{path}.{sub}", field, value[sub], problems)
        return
    if t == "array":
        if not isinstance(value, list):
            problems.append(Problem(path, "type", spec["rule"], f"expected an array, got {_tn(value)}"))
            return
        for i, item in enumerate(value):
            _scalar(f"{path}[{i}]", item, spec["item_type"], spec.get("min"), spec.get("max"),
                    spec.get("choices"), spec["rule"], problems)
        return
    _scalar(path, value, t, spec.get("min"), spec.get("max"), spec.get("choices"), spec["rule"], problems)


def _matches(member, value, lo, hi, choices) -> bool:
    """One union member's check: the value is of that scalar type, within its range / among its choices."""
    if member == "bool":
        return isinstance(value, bool)
    if member == "int":
        if isinstance(value, bool) or not isinstance(value, int):
            return False
    elif member == "float":
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            return False
    elif member == "string":
        if not isinstance(value, str):
            return False
        if choices is not None and value not in choices:
            return False
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        if lo is not None and value < lo:
            return False
        if hi is not None and value > hi:
            return False
    return True


def _member_desc(member, spec) -> str:
    """A union member as the error message words it: the type, with its range / choices when it carries any."""
    lo, hi = spec.get("min"), spec.get("max")
    if member in ("int", "float") and (lo is not None or hi is not None):
        return f"{member} in [{-float('inf') if lo is None else lo}, {float('inf') if hi is None else hi}]"
    if member == "string" and spec.get("choices") is not None:
        return f"string in {spec['choices']}"
    return member


def _scalar(path, value, t, lo, hi, choices, rule, problems):
    if t == "bool":
        if not isinstance(value, bool):
            problems.append(Problem(path, "type", rule, f"expected a bool, got {_tn(value)}"))
        return
    if t == "int":
        if isinstance(value, bool) or not isinstance(value, int):
            problems.append(Problem(path, "type", rule, f"expected an int, got {_tn(value)}"))
            return
    elif t == "float":
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            problems.append(Problem(path, "type", rule, f"expected a number, got {_tn(value)}"))
            return
    elif t == "string":
        if not isinstance(value, str):
            problems.append(Problem(path, "type", rule, f"expected a string, got {_tn(value)}"))
            return
        if choices is not None and value not in choices:
            problems.append(Problem(path, "value", rule,
                                    f"expected one of {choices}, got {value!r}"))
            return
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        if lo is not None and value < lo:
            problems.append(Problem(path, "range", rule,
                                    f"expected at least {lo}, got {value}"))
        elif hi is not None and value > hi:
            problems.append(Problem(path, "range", rule,
                                    f"expected at most {hi}, got {value}"))


def resolve(settings, schema=None) -> dict:
    """The effective settings: the user's keys kept as they are (tables merged over the field defaults),
    every absent key filled with the schema's default - a table's default assembled from its fields'.
    A sentinel default (full_context_conversations' "parallel") stays the sentinel string: mapping it to
    the config's parallel count is the caller's (P3).  Settings that do not validate raise
    SettingsError carrying every problem - resolve never drops a key it cannot resolve."""
    schema = load_schema() if schema is None else schema
    problems = validate(settings, schema)
    if problems:
        raise SettingsError(problems)
    out = {}
    for key, spec in schema.items():
        if key in settings:
            out[key] = _merge(spec, settings[key])
        else:
            d = _default(spec)
            if d is not _NO_DEFAULT:
                out[key] = d
    return out


def _default(spec):
    if spec["type"] == "table":
        out = {}
        for name, field in spec["fields"].items():
            d = _default(field)
            if d is not _NO_DEFAULT:
                out[name] = d
        return out
    return spec.get("default", _NO_DEFAULT)


def _merge(spec, value):
    if spec["type"] != "table" or spec.get("free"):
        return value            # a free table's content is the user's own (mcp_servers): kept as it is
    out = {}
    for name, field in spec["fields"].items():
        if name in value:
            out[name] = _merge(field, value[name])
        else:
            d = _default(field)
            if d is not _NO_DEFAULT:
                out[name] = d
    return out


def defaults(schema=None) -> dict:
    """The effective settings with nothing set: the schema's defaults - every key seeded here keeps
    1.3.10 behaviour (shared, no caps, every conversation guaranteed, Turbo off, profiles honoured)."""
    return resolve({}, schema)


# ----------------------------------------------------------------------------------------- the mapping (1.4 P6)
#
# Every schema entry may name the old flag ("--port") / config JSON key ("gpu") it replaces (`replaces`).
# The old form keeps working exactly as today - nothing here changes a value - and a start that uses one
# says so in ONE line naming the settings key that replaces it (deprecation_note, wired into
# serve/server.py's main() and saguaro.py's main()).  Migrating a config's old keys into its "settings"
# block is the caller's (P6 item 10: the stock update migrates the live configs).

def _walk(schema, prefix=""):
    """Every entry of a schema as (dotted path, entry), parents before fields."""
    for key, entry in schema.items():
        yield f"{prefix}{key}", entry
        yield from _walk(entry["fields"], f"{prefix}{key}.")


def replaced_by(schema=None) -> dict:
    """{old form: the settings key's dotted path}: every entry's `replaces` - a "--flag" CLI flag or a
    config JSON key - mapped to the key that replaces it.  The mapping the deprecation note reads."""
    schema = load_schema() if schema is None else schema
    out = {}
    for path, entry in _walk(schema):
        for old in entry.get("replaces") or []:
            out[old] = path
    return out


def deprecated_flags(argv=None, schema=None) -> list:
    """The old CLI flags a command line uses, as [(flag, key)], sorted by the flag: a token equal to the
    flag, or "--flag=value".  argv defaults to this process's (without the script name)."""
    argv = list(sys.argv[1:] if argv is None else argv)
    out = [(old, key) for old, key in sorted(replaced_by(schema).items())
           if old.startswith("--") and any(tok == old or tok.startswith(old + "=") for tok in argv)]
    return out


def deprecated_keys(cfg=None, schema=None) -> list:
    """The old config JSON keys a config carries, as [(key, settings path)], sorted by the old key.  A
    config that is not a dict carries none."""
    if not isinstance(cfg, dict):
        return []
    return [(old, key) for old, key in sorted(replaced_by(schema).items())
            if not old.startswith("--") and old in cfg]


def deprecated_forms(argv=None, cfg=None, schema=None) -> list:
    """The old forms in use - flags and config keys together - as [(old, key)], flags first, each group
    sorted."""
    return deprecated_flags(argv, schema) + deprecated_keys(cfg, schema)


def deprecation_note(argv=None, cfg=None, schema=None, flags=True) -> str | None:
    """The ONE start line for the old forms a start uses (the plan's "a one-line deprecation note in the
    log"): every old flag / config key and the settings key that replaces it.  None when there are none.
    `flags=False` skips the command line (serve/server.py passes it when saguaro.py spawned the server
    with --parent-pipe: the parent passes the flags, the user typed none).  Message only."""
    used = (deprecated_flags(argv, schema) if flags else []) + deprecated_keys(cfg, schema)
    if not used:
        return None
    pairs = "; ".join(f"{old} -> settings.{key}" for old, key in used)
    return (f"[saguaro] {len(used)} old setting form{'s' if len(used) > 1 else ''} still working, replaced "
            f"by the config's \"settings\" block (config/settings.toml, docs/SETTINGS.md): {pairs}")


def validate_config(cfg, schema=None) -> list:
    """A model config's "settings" block as problems (each key prefixed "settings.").  A config without
    a settings block is valid; a block that is not a table, or a config that is not an object, is one
    type problem."""
    schema = load_schema() if schema is None else schema
    if not isinstance(cfg, dict):
        return [Problem("<config>", "type", None, f"expected a config object, got {_tn(cfg)}")]
    block = cfg.get("settings")
    if block is None:
        return []
    if not isinstance(block, dict):
        return [Problem("settings", "type", None, f"expected a settings table, got {_tn(block)}")]
    return validate(block, schema, prefix="settings.")


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--schema", default=None, help="the settings schema (default config/settings.toml)")
    ap.add_argument("configs", nargs="+", help="model config JSON files whose \"settings\" block to validate")
    a = ap.parse_args(argv)
    try:
        schema = load_schema(a.schema)
    except ValueError as e:
        print(str(e), file=sys.stderr)
        return 2
    rc = 0
    for name in a.configs:
        try:
            cfg = json.loads(Path(name).read_text(encoding="utf-8-sig"))
        except (OSError, ValueError) as e:
            print(f"{name}: cannot read: {e}", file=sys.stderr)
            rc = 2
            continue
        for p in validate_config(cfg, schema):
            print(f"{name}: {p}")
            rc = 1
    return rc


if __name__ == "__main__":
    raise SystemExit(main())