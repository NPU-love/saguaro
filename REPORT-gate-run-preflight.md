# REPORT-gate-run-preflight - PLAN gate-run-preflight: the G-gate preflights can pass on any host

Role: coder, unattended. Base: int-p3d (16db01c3af, the int-p3d review tip) on branch saguaro/q1-gate-run-preflight.
The run stayed inside the worktree (relative paths only; every fake under scratch/, gitignored and cleaned), ran no
GPU code (no CUDA/HIP test binaries, no engine, no nvidia-smi - not even the stub; the test runs carried an empty
CUDA_VISIBLE_DEVICES), started no sub-agents, and asked no questions.

The plan's two refusals that stopped every G-gate run on mangonel (mangonel-g4.out, 12-18 10:17 PST) are fixed:
the clock-lock check now parses the real `llm-gpu-clocks status` per-card CSV instead of hunting a "locked" word
that never appears, and the clean-build check binds only the gates that report numbers, so the behaviour steps
(G4/GM) run while build-stamp-1310's marker/stamp writers are still in review. The CLAIM tag check's wanted shape
("CLAIM gate-<G>-<host>:") is now said in --help and in the refusal's fix line.

## 1. What changed, and the files

- **tools/gate/run.py** (three changes, one per plan item):
  - **item 1, the clock lock**: `clocks_state(rc, output, pin_mhz)` parses the real status output - per-card CSV
    ("0, 1590 MHz, 42.51 W, 44.50": card, SM clock, power, temperature; the helper /usr/local/sbin/llm-gpu-clocks
    pins with `nvidia-smi -lgc 1590,1590`, unlocked idle T4s read 300-585 MHz). Locked only when the command
    SUCCEEDED (rc == 0) and EVERY card's line reads the pinned SM clock; an output that plainly says
    "unlocked"/"not locked" still answers False (the pre-existing word path, kept and still tested); anything else
    - a failed command, a line that does not parse, a card off the pin, an empty answer, no pin named - is
    unknown, and unknown refuses (the gate may not call a measurement clock-locked it cannot read). The pin is
    never hard-coded in the check: the new `clock_pin(host)` reads SAGUARO_CLOCK_PIN_MHZ (a malformed value is
    unknown, not a silent fall-through) else the new per-host table `HOST_CLOCK_PINS` (mangonel: 1590, the T4s'
    pinned SM clock - the only multi-card NVIDIA box in the tables; p40/paul are single-card and skip). The
    unknown refusal names what locked would have to read (the pin and the host) or, when no pin is named, names
    both sources (the env and the table) as the fix. `clocks_refusal` passes the host's pin through.
  - **item 2, the clean-build binding**: the new `TIMING_GATES = ("GS", "G2", "G3")` - the gates that report
    numbers (PERF-8: a number only from a known build): GS (the stamp gate itself - the clean-build check is its
    purpose), G2 (the KL numbers) and G3 (the speed/timing numbers). `gs_checks` already carries the gate name, so
    the binding is per-gate with no signature change: a bound gate refuses as before (marker missing / stamp file
    missing / disagreeing / another tree, each with its fix); G0/G1 (byte-equality / greedy identity) and G4/GM
    (behaviour - a step's exit code is its verdict) run with the check listed as ok with the "not a timing gate"
    detail (`NOT_A_TIMING_GATE`, naming build-stamp-1310 in review) in the checks list and the result JSON. No
    marker is faked - nothing writes build/<engine>.clean + <engine>.stamp yet, and the note says so.
  - **item 3, the CLAIM tag shape**: --claim-tag's --help now reads 'default gate-<gate>-<host>: the line reads
    "CLAIM gate-<G>-<host>: <note> <date>" in /tmp/gpu-status', and `claim_refusal`'s fix line names the tag
    shape ("one \"CLAIM {tag}: <note> <date>\" line - the tag reads gate-<G>-<host>, the tools/ik2/claim.sh
    pattern").
- **tools/gate/test_gate_run.py** (49 -> 55 tests): the locked fake is now the REAL locked CSV; new - the real
  idle output (300-585 MHz) refuses, a partially-pinned card refuses, the `clocks_state` pin matrix (pin / no pin
  / wrong pin / rc failure / empty / no-commas / plain "unlocked" word / a 1500 pin), the env-vs-table pin source
  (incl. the malformed-env case and the fall-back to the table), an untabled multi-card NVIDIA host refusing with
  both sources named then passing with the env pin; the CLAIM shape test drives main(--help) (wrap-normalised -
  argparse reflows the help) and the refusal string. The word-based tests keep their shapes.
- **tools/gate/test_gate_fold.py** (37 -> 42 tests): the binding matrix over all six landed gates (bound gates
  refuse [clean build] with their fix over a marker-less build; unbound pass the check with the "not a timing
  gate" detail), G4's judge run passing end to end with the detail in its result JSON, and G3/G2/GS each still
  refusing without the marker (no result JSON written).
- **REPORT-gate-run-preflight.md** (this file).

Nothing else in the tree was touched. serve/qfn_engine.py and every engine file are untouched; no CMake change;
the gate modules g0.py ... g4.py are untouched (the binding lives in run.py's gs_checks, which already knew the
gate name).

## 2. The plan's items mapped to commits

| Plan item | Commit | What landed |
|---|---|---|
| 1. clock lock: parse the CSV, the pin from SAGUARO_CLOCK_PIN_MHZ or a per-host table, unknown on anything else; tests with both real outputs | b6e8f8fee6 | `clocks_state`'s CSV parse + `clock_pin` + `HOST_CLOCK_PINS`/`CLOCK_PIN_ENV`; the refusal names the pin or both sources; the locked fake in the tests is the real CSV and the idle CSV refuses. **Answers REPORT-p0-gate-run.md's open question 1** (below). |
| 2. clean build: the check binds only the gates that report numbers; G4/GM run with it listed as "not a timing gate"; no faked marker | 7d6e68a46a | `TIMING_GATES = ("GS", "G2", "G3")` + the `NOT_A_TIMING_GATE` row in gs_checks; the fold tests pin the binding matrix and the four gate-level outcomes. The plan names "G3 and the timing steps"; G2 reports numbers too (its result JSON carries kl_mean/floor_mean - PERF-8's "numbers only from known builds"), so it is bound as well, and GS is bound because the clean-build check IS the stamp gate's purpose - see open question 1. |
| (Also) the CLAIM tag check wants "CLAIM gate-<G>-<host>:" - say so in --help and in the refusal's fix line | b0290ee834 | --claim-tag's help and claim_refusal's fix line both state the shape; the test drives main(--help) and the refusal string. |

## 3. Tests run and their results

Run one at a time, CPU-only, with the sanctioned venv python and an empty CUDA_VISIBLE_DEVICES; logs stayed under
scratch/ (the test modules' own fakes, cleaned by their tearDown):

| Module | Result |
|---|---|
| tools/gate/test_gate_run.py | **55 tests OK** in 0.93 s - the final run after the last commit's edit (the intermediate runs during the work: 54 OK after item 1, 55 after item 3's first draft failed only on argparse's help wrap - the test now normalises the wrap) |
| tools/gate/test_gate_fold.py | **42 tests OK** in 0.36 s - the final run (the intermediate run after item 2's first draft failed on the test's own assertion - a bound gate's check row is ok=False when it refuses, not ok=True) |
| `python -m py_compile tools/gate/run.py g0..g4.py` | OK |

No card time of any kind: the clock-status runner is a lambda in every test that reaches it (the one pre-existing
test that calls run_gate without one - the G0-G4 fold test - reaches the real runner only to have `sudo -n
llm-gpu-clocks` fail on this non-card box, as it always has), and the tree stamp is the placeholder's own
in-repo `git rev-parse` or a literal.

## 4. REPORT-p0-gate-run.md's open question 1 - answered

The open question was: "`llm-gpu-clocks status`'s wording is unverified - the parser contract: locked only when
the output says 'locked' and not 'unlocked'/'not locked'; anything else is unknown ... Confirm the real status
output on mangonel and adjust `clocks_state` if it differs." The real output (mangonel-g4.out, 12-18) differs: it
is per-card CSV with no "locked" word at all, which is exactly why every G-gate refused. `clocks_state` is
adjusted as the plan's item 1 says (CSV parse; locked when every card reads the pinned SM clock; the pin from
SAGUARO_CLOCK_PIN_MHZ or HOST_CLOCK_PINS; unknown on anything else). What remains for the manager is the real-host
confirmation of the parse against the live tool (section 5's item 1) - the parser now reads the shape the real
output has, with both the locked and the idle shapes pinned by tests.

## 5. GPU work left to the manager (none run here)

1. **mangonel, the real clock parse**: the real `sudo -n llm-gpu-clocks status` with the clocks locked (every
   card at 1590 - the helper's `nvidia-smi -lgc 1590,1590`) and idle (300-585 MHz), through `--gate GS` and
   `--gate G4`: locked answers "clocks: locked", idle refuses "cannot be read" naming the 1590 pin; and a G4 run
   past the clock check with the "not a timing gate" clean-build row in its result JSON.
2. **The refusals on a real host** (at least mangonel): a Turbo config, a missing CLAIM line (the fix line now
   says the shape to write: "CLAIM gate-GS-mangonel: <note> <date>"), an unknown host without SAGUARO_CLOCK_PIN_MHZ.
3. **The bound gates' real runs** (GS, G2, G3) once build-stamp-1310 merges: its build step must write the SAME
   stamp into build/<engine>.clean and <engine>.stamp that tree_stamp() resolves (the git-tree hash placeholder
   until then - tree_stamp's TODO names the swap); until it merges, those gates refuse a marker-less build by
   design, and the unbound gates' JSON row says so.
4. **mortar (9070 XT, HIP)**: the AMD skip note; **p40/paul** and **the Mac**: the single-card / non-NVIDIA skip
   notes; the release_gate wiring with --claim-tag (P0 item 3) unchanged by this run.
5. **A card number taken through the gate end to end** (the PERF-8 chain): one G3 run on a clean build whose
   marker/stamp carry the tree stamp, once item 3 above lands.

## 6. Open questions

1. **G2's binding is this run's reading of the plan.** The plan says the check "binds only gates that report
   numbers (G3 and the timing steps)" and names G4/GM as running without it. G2 reports numbers too (kl_mean /
   floor_mean in its result JSON), and PERF-8 is about numbers, so G2 is bound (with GS, the stamp gate itself -
   unbinding it would unmake the gate). If the intent was G3-only, the change is one word in TIMING_GATES.
2. **A parsed-but-unpinned CSV answers unknown, per the plan** ("unknown on anything else"): the idle real output
   refuses with "cannot be read ... fix: run it by hand and lock the clocks" rather than the "not locked" wording
   (which stays for an output that plainly says "unlocked"/"not locked"). If the manager prefers the "not locked"
   refusal for a fully-parsed CSV whose cards sit off the pin, it is a small change in clocks_state.
3. **HOST_CLOCK_PINS names mangonel only** (1590, the T4s' pinned SM clock). p40/paul are single-card (the check
   skips); a new multi-card NVIDIA box needs a table row or SAGUARO_CLOCK_PIN_MHZ, or it refuses with both
   sources named. If the helper's pin ever moves on mangonel (a different card generation), the table is the
   place.
4. **build-stamp-1310 is still in review** (the plan's own note): until it merges, the bound gates (GS, G2, G3)
   refuse a marker-less build - by design, and the unbound gates' "not a timing gate" row names it. The
   placeholder's clause for whoever lands the build step (write the same stamp the gate resolves) stands, per
   tree_stamp's TODO.
5. **The clock check still reads the status without flock** and the claim check reads /tmp/gpu-status without
   flock (REPORT-p0-gate-run's open questions 5-7 stand unchanged by this run).

## 7. House notes

- Committed per step with named paths (never `git add -A`): item 1 at b6e8f8fee6, item 2 at 7d6e68a46a, item 3 at
  b0290ee834, this report committed with `git add -f` past the shared info/exclude that names REPORT-*.md (line
  1845, the house way); PLAN-gate-run-preflight.md stays untracked (it is on the exclude, line 1844, as the plan's
  copies do). No Co-Authored-By / Claude-Session / Assisted-by lines; no git stash; no cd.
- scratch/ is gitignored and was left clean (the test modules' fakes clean up after themselves); nothing outside
  the worktree was read, listed or written - /tmp/gpu-status was never touched (the tests pass fake status files
  under scratch/), and no GPU, engine or nvidia-smi load ran at any point.