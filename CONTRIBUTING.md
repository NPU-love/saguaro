# Contributing to Saguaro

Reports and pull requests are welcome. These are what helps most.

## A speed report or a new machine

Open an issue with the [test-report template](https://github.com/ksanislo/saguaro/issues/new?template=test-report.md)
and attach `saguaro-report.txt`: `./saguaro.sh --report` writes it (Windows: `START-SAGUARO.bat --report`); run
`./saguaro.sh --bench` first and the report carries the speed results too. The whole round - the bench, a long
conversation, one picture, your usual client - is in [docs/TESTING.md](docs/TESTING.md). Name your version
(`VERSION`, or the commit) and say what you measured and what you didn't.

## A bug

Run `./saguaro.sh --report` right after the failure and attach `saguaro-report.txt`. If the engine stopped, add
the end of its log (the `.log` next to your `saguaro-*.json`).

## A pull request

- **Base it on `main`** and keep it to one topic. New work targets `main` (the 1.4 line); the `release/1.3.x`
  branch takes bug-fix PRs only.
- **Measure before and after** on your hardware, same harness, and put the numbers in the description. If the
  output changes (it can: which expert runs on the CPU or the GPU changes the last bits), say so.
- **New settings** are `SAGUARO_*` environment variables, off or at today's behaviour by default unless measured
  better, with a row in [docs/SETTINGS.md](docs/SETTINGS.md).
- **Tests with the change**, and comments only where the code is not plain.
- **AMD (HIP) is a first-class platform:** keep NVIDIA's code path unchanged; a change that breaks the AMD build
  is a regression. A new CUDA runtime or cuBLAS call needs its mapping in the HIP compatibility headers -
  `python tools/check_hip_compat.py` names any missing one, and `python tools/hip_syntax_check.py --rocm <ROCm>`
  runs every HIP source through ROCm's clang with no AMD GPU needed (see the tool's help).

## What the checks run

Every push and pull request runs the GitHub Actions checks (`.github/workflows/tests.yml`), with no GPU needed:

- the docs-vs-code checks (settings, models, API routes), the spec trace, the AMD name mapping, the Pascal-tier
  guards and the raw-allocation lint;
- the C++ CPU tests and the CPU-only ctest suite;
- the server tests;
- the installer and tools tests.

A pull request is merged only when they pass. Before merging we also build every target and run the GPU tests
on our own cards.

## Supported platforms

- **NVIDIA:** compute capability 6.0 (Pascal) and newer; which models run on which card:
  [docs/SETUP.md](docs/SETUP.md#what-you-need).
- **AMD:** RDNA 3 / RDNA 4 and the halo APUs with ROCm 7 ([docs/AMD_SAGUARO.md](docs/AMD_SAGUARO.md));
  an AMD build break is a regression.
- **Apple Silicon (Metal):** [docs/METAL.md](docs/METAL.md).
- **Windows:** [docs/WINDOWS.md](docs/WINDOWS.md).

## Licence

Saguaro is MIT-licensed ([LICENSE](LICENSE)). Contributors keep their copyright; there is no CLA - a pull request
is submitted under the same MIT licence as the rest of the project.

Every merged change ships in a release (`CHANGELOG.md`), with credit.