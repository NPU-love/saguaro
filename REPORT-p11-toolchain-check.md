# REPORT-p11-toolchain-check.md - P11 item 3: the setup checks the toolchain per card set (D-014)

Base: int-14b (8136ddd990). CPU only. Branch: saguaro/q1-p11-toolchain-check.

## What the plan asked, and what the base already carried

PLAN-p11-toolchain-check.md asks for the setup to check the toolchain per card set up front (D-014,
ref/PLAN-migration.md P11 item 3): from the detected cards, which toolchain each card set needs, which
nvcc/hipcc versions are installed (all CUDA roots, not only PATH), either pick the right one or stop before
any build with one clear line (what is missing + the install hint per OS); a mixed box (P40 + newer) needs
both - say so; tests with fake card lists and fake toolkit roots (no GPU); a CHANGELOG bullet for the next
1.4 beta.

The audit found most of the CUDA machinery already in the base, landed by u4 (a8b48bb32d) and the Pascal
work, all in saguaro.py's setup path (check_pc) and tools/build.py:

- `nvcc_range(archs)` - the toolkit window per card set: Pascal/Volta (sm < 75) need CUDA 12.x (CUDA 13
  dropped them), Blackwell (sm >= 100) needs 12.8+, a Turing-or-newer set has no upper bound;
- `nvcc_candidates()` / `find_nvcc()` / `pick_nvcc()` - every toolkit root (PATH, CUDA_PATH, /usr/local/cuda*,
  /opt/cuda*, /usr/bin/nvcc; Windows: Program Files), the newest that fits the set picked;
- `toolkit_hint(archs)` - the install hint per OS (Ubuntu's package or NVIDIA's; Windows' download);
- `cuda_arch_refusal()` - an explicitly given --nvcc refused up front when its release dropped the archs;
- check_pc's problems list - everything missing said at once, `fail` before any configure or compile, so the
  late 'Unsupported gpu architecture compute_70' mid-compile is no longer how a Pascal box on CUDA 13 finds
  out (the mid-compile hint at compile_engine's stop() stays for the paths it still covers);
- the HIP side (check_hip_pc) already stops before any build when ROCm is older than 7, with the hint.

What was missing against the plan, and what this run added:

1. **The mixed box (P40 + newer) was never told it needs both toolchains** (the plan: "say so"). Added:
   `mixed_toolchain_note(archs)` (saguaro.py, beside toolkit_hint) - None for a one-class set; for a set that
   mixes sm < 75 with sm >= 75, the line naming both classes, the older cards' CUDA 12.x need (CUDA 13 dropped
   Pascal and Volta), that the newest CUDA 12.x installed compiles both classes (the oldest card decides,
   D-014). check_pc says it (warn) right after the toolkit check, on the chosen cards' archs - before any
   build, and beside the problems lines when the box has no fitting toolkit at all (a mixed box with only
   13.x is told AND stopped).
2. **One more toolkit root scanned**: `nvcc_candidates()` now reads `CUDA_HOME` beside `CUDA_PATH` and PATH
   ("all CUDA roots, not only PATH"; the two env names installers set, either may point at a root without the
   other). Both platform branches carry it.
3. **The hipcc version is said where the check runs**: check_hip_pc's ok line now names the hipcc version it
   gated on (Linux: the ROCm 7 gate's version, read once into `hv`; Windows: the hipcc.exe it gates on, absent
   when there is none) - the plan's "which nvcc/hipcc versions are installed".
4. **The plan's tests**: tools/test_toolchain_check.py, new (see below).
5. **The CHANGELOG bullet** for the next 1.4 beta, under a new "### Saguaro 1.4 beta (unreleased)" section
   (the tree had no 1.4 section; the shape follows the p6-delete-names branch's 1.4 bullet, c4ba9ce347).

## What changed, per step (one commit each)

- **Step 1 - 11ce5fcf12** - saguaro.py: `mixed_toolchain_note()` + its call in check_pc (warn, after the
  toolkit check); `CUDA_HOME` in `nvcc_candidates()`; check_hip_pc's hipcc version on its ok line (both
  platform paths).
- **Step 2 - 223255d35a** - tools/test_toolchain_check.py (new, 11 tests): the plan's "fake card lists and
  fake toolkit roots (no GPU)":
  - ToolchainWindow: nvcc_range per set (Pascal/Volta/Turing/newer/Blackwell/mixed), pick_nvcc's
    newest-that-fits (only-13 reported not built with; nothing installed and a silent nvcc both (None, None)),
    toolkit_hint per OS, mixed_toolchain_note (both classes named, D-014 cited, order-insensitive; None for
    every one-class set).
  - ToolkitRoots: find_nvcc over a fake root pair (cuda-12.8 + cuda-13.0 in a tempdir, versions stubbed):
    12.8 for Pascal, 13.0 for a newer set, 12.8 for the mixed set, --nvcc honoured as given; a root whose nvcc
    will not answer skipped; CUDA_HOME's bin/nvcc a candidate beside PATH's and /usr/bin's (Path.glob stubbed
    empty so /usr/local and /opt stay deterministic).
  - SetupSaysSo: check_pc end to end on fake card lists - the mixed box (Tesla P40 + Tesla T4, GLM) is told
    and sets up on the 12.8 given; one-class boxes get no mixed line; Pascal with only CUDA 13 stops before
    any build with the reason, the want ("CUDA 12.0 or newer but older than 13.0") and the hint; the mixed box
    with only 13.x is told AND stops.
- **Step 3 - 0ee0eaaf9b** - CHANGELOG.md: the 1.4 beta section + bullet (above).
- **Step 4** - this report.

## Tests run (the plan names no module; these are the ones over the changed code), one at a time, all CPU

| Module | Result |
|---|---|
| tools.test_toolchain_check (new) | 11 OK |
| tools.test_maya_pascal | 4 OK |
| tools.test_setup_clangcl (CudaPathToolkit: nvcc_candidates/find_nvcc) | 29 OK |
| tools.test_setup_qfn (PascalForQfn: the toolkit rule, check_pc) | 219 OK (skipped=1, the pre-existing skip) |
| tools.test_setup_all_gpus (check_pc end to end) | 4 OK |
| tools.test_maya_hip (check_hip_pc) | 65 OK |
| tools.test_build_py (resolve_cuda / toolchain_for) | 19 OK |

No GPU, no engine, no CUDA/HIP test binary, no nvidia-smi; py_compile of saguaro.py clean; the scratch probes
(scratch/probe1.py, probe2.py, probe3.py, probe4.py - the note's output, the capture bug found while writing
the tests) stay under scratch/ (git-ignored).

## GPU work owed to the manager (none run here, by rule)

- A real mixed box (P40 + a sm_75-or-newer card): the setup's mixed line, the 12.x pick and the engine build
  with it (the qfn/qwen4 mixed-list caveat check_pc already warns about is a separate, pre-existing engine
  limitation, untouched here).
- A Pascal box with only CUDA 13 installed: the stop-before-build line and hint, on the real nvcc scan
  (the tests stub the versions).
- The HIP ok line's hipcc version on a real ROCm 7 install (Linux and Windows).
- D-014's card tests when they land: 12.x on the P40, 13.x on the T4 (the plan's P11 context).

## Open questions

- O1: the plan's "a mixed box needs both" is said as "both toolchain classes matter; the newest 12.x found
  compiles both (the oldest card decides, D-014)" - one 12.x toolkit does build both classes, so the line
  names what the box needs (12.x for the older cards, the current one for the newer) and what the setup does,
  rather than demanding two installed toolkits. If Ken wants the line to ask for both installed, it is a
  one-string change in mixed_toolchain_note.
- O2: the boundary is the code's (sm < 75 = the older class, matching nvcc_range and toolkit_hint: Pascal and
  Volta), while D-014's text says "Pascal/Turing/Volta" for the older toolchain - CUDA 13 does build Turing
  (sm_75), and the tree has always cut at 75; the note follows the code.
- O3: tools/build.py (--arch builds) resolves the same window and refuses an unfitting --nvcc, but detects no
  cards, so the mixed line is a setup-only (check_pc) thing there; a --arch build crossing the boundary gets
  no line. Left as is: build.py's caller named the archs on purpose.
- O4: the plan says "REPORT-p11-toolchain-check.md untracked"; the job's brief says write and commit it. It
  is committed here (force-added past the shared info/exclude that names it, line 1651 - the house way), the
  deviation disclosed.
- O5: no prebuilt packages exist in this tree yet (D-014's two prebuilts are P11 item 6), so the mixed line
  says nothing about them; when they land, the line may want to name which package fits a mixed box (none
  alone) - flagged for that item, not changed here.

## Rules checked

No GPU (no CUDA/HIP test binary, no engine, no nvidia-smi load - GPU tests listed above for the manager);
worktree containment (every path relative; the only absolute path typed is the venv's python); temp files and
probe output under scratch/; the plan's/named modules run one at a time; serve/qfn_engine.py untouched (0-line
diff); commits after each numbered step with named paths only (never git add -A); no cd, no git stash, no
pkill/pgrep -f; no sub-agents; no questions asked (unattended run); no Co-Authored-By / Claude-Session /
Assisted-by lines; the CHANGELOG edit ASCII-only; D-014 and ref/PLAN-migration.md P1/P11 read and applied.