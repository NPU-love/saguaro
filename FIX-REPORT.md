# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, one finding) over `git diff 03991d8aa7..e3e8b733b4`. This pass ran
unattended inside the worktree: two fix commits (617f4d1497 INFO-1, 29b9acfa6c INFO-2), the plan's one named
test module re-run after each (`TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest
tools.test_agent_gaps`, 24 OK both times, CPU only, one at a time), py_compile clean, and this report. No GPU,
no engine build, no nvidia-smi; nothing read, listed or written outside the worktree.

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

Why not: the finding's own basis was re-verified in this pass, every leg holds, and the fix is structurally
impossible from inside the worktree:

- The plan names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log. This task's run rules forbid reading,
  listing or writing any path outside the worktree (no /opt/llm - such a command is refused AND ends the run);
  the only sanctioned absolute path is the venv interpreter. The plan and the rules conflict directly, and the
  review itself ruled this a manager disposition, not a worktree fix ("Nothing further can be done in the
  worktree ... scoped below so the manager can disposition it in one step").
- No copy of the production log exists in the worktree or its git history - re-verified here, not just trusted:
  `find . -name "*.log"` (relative) lists only serve/testdata/load-*.log, tools/card_tests/testdata console
  logs, bench/results engine logs and the coder's own scratch/agent-gaps synthetics; `git log --all
  --diff-filter=A -- "*.log"` adds only those; `-S` over the log's name finds only report-text references.
- House precedent: e43bc40392 (REPORT-rc1-soak-paul.md) and tools/qwen4/test_ckpt_reuse_bench.py's docstring
  record the same finding and the same handling - tool + exact commands committed, production run left to the
  manager.
- What the manager does (REPORT-p0-agent-gaps.md §3 carries the exact commands, unchanged and verified ready):
  step 0 settles whether `"turn_log"` is on; commands 1-4 cover the mangonel .log, the mangonel turn records
  with the client log, mortar, and the pooled one-window run D-027 wants. Two structural caveats stand:
  (a) the .log itself will refuse rc 2 - the production build writes no request tags (re-verified in this
  pass: HEAD's serve/server.py has no `logctx.begin` call, and the tags v1.3.2-rc2..v1.3.9 would need never
  landed on this branch's first-parent lineage), so the numbers can only come from `<stem>-turns.jsonl`;
  (b) those records exist only with `"turn_log": true` in the host's config - if off, the options are
  enable-and-wait 14+ days or the 1000-turn GET /metrics/turns ring. The tool prints the numbers and the
  proposed recent_s when it runs.

The coder-side deliverables (tool, report, exact commands) were complete and verified before this pass; this
pass added nothing that could substitute for the run without violating the run rules, so the finding routes to
the manager exactly as the review scoped it.

## INFO-1 - the imprecise "0fd9d1a05c merge dropped it" attribution: FIXED (617f4d1497)

Facts re-verified before rewording: `git show 0fd9d1a05c:serve/server.py` still carries `logctx.begin` at its
:5656; `git log --first-parent -S "logctx.begin" -- serve/server.py` is empty (and neither 9ee849e940 nor
0fd9d1a05c is on HEAD's first-parent path); 9ee849e940's diff adds the call (0 -> 1); HEAD's serve/server.py
has no call; tags v1.3.2-rc2, v1.3.4 and v1.3.9 each count 0. Changed in two places, same wording:

- REPORT-p0-agent-gaps.md §2: "the wiring was added at 9ee849e940 (2026-10-22) on a dev line and never landed
  on this branch's first-parent lineage (the 0fd9d1a05c merge of 2026-10-24 still carries it in its own tree,
  at its server.py:5656, but is off that lineage ...), so HEAD has no call to it; no release tag v1.3.2-rc2 ..
  v1.3.9 carries it either".
- tools/measure/agent_gaps.py's module docstring: same correction (it also named v1.3.4..v1.3.9 where the
  verified span is v1.3.2-rc2..v1.3.9).

Docs/docstring only - no behaviour change; the substantive claims (HEAD writes no tags, the tool's refusal path
is correct) were always right, as the review said.

## INFO-2 - kind_from_ua's missing [:24] truncation: FIXED (29b9acfa6c)

tools/measure/agent_gaps.py's `kind_from_ua` fallback token now truncates to 24 characters
(`tok[:24]`), matching logctx.client_kind's `a.split("/")[0][:24]` (serve/logctx.py) - the piece the review
flagged. One new test pin in test_kind_from_ua_and_api: a 31-char tool token comes back as its first 24
("some-tool-with-a-very-long-name/1.0" -> "some-tool-with-a-very-lo"). The review's other two INFO-2 items are
deliberate, disclosed deviations that stay: +hermes (client_kind knows no Hermes) and Mozilla collapsed to one
web-ui kind instead of the referer-based strata-web / llama-swap-ui / browser split (the server log carries no
Referer, so the page's route is not told). Minor note kept honest: client_kind leaves the curl/python/wget/
go-http tokens untruncated; the tool now truncates them too - those tokens are short in practice, and one
uniform rule beats replicating client_kind's branch for a cosmetic difference.

## INFO-3 - META_KV_RE splits a value at any later `key=`: NOT CHANGED (the review's own call: no action owed)

Why not: the review rated it "pathological at worst" and owed nothing, and the fix is not cheap-but-safe - a
correct disambiguation would need the writer's key vocabulary, and that vocabulary is not closed: conv_meta_text
(serve/server.py:3877-3879) joins client_identity()'s meta, whose `metadata.*` keys come from the request body
and are client-controlled, so any hardcoded key list just trades one ambiguity for another. Meanwhile the blast
radius is nil: parse_meta's only consumer reads `user-agent` (agent_gaps.py's read_log), real User-Agent strings
carry no embedded " word=" tokens, and the writer truncates every value to 64 characters, so even a pathological
value can only shorten the one field the tool reads. Left as disclosed.

## INFO-4 - log mode untested against a real tagged log: NOT ADDRESSABLE (none exists)

Why not: no tagged log exists in the tree or history - the tagged era was never released, and this pass
re-verified the wiring never landed on this branch's first-parent lineage (INFO-1's checks), so no commit can
produce one. The mode is tested against the shapes logctx.py's tags() and tools/soak_report.py's DONE_RE pin
(identical regexes), and the review re-verified the refusal path live on both real untagged fixtures (rc 2,
naming the turn records). Disclosed at REPORT §6 item 7; stands.

## Tests run in this pass

One module, one at a time, CPU only, temp files under scratch/ via TMPDIR:

| Run | Result |
|---|---|
| `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` (after 617f4d1497, the docstring/report fix) | 24 OK (0.06 s) |
| same, after 29b9acfa6c (the truncation fix + its new pin) | **24 OK** (0.04 s) |

Plus py_compile clean on tools/measure/agent_gaps.py and tools/test_agent_gaps.py. No test changed from
answered to refused; the only assertion change is the one added pin.

## GPU tests left to the manager

**None.** This task remains a CPU-only, read-only log/record tool: no engine build, no card run, no nvidia-smi
load, nothing owed on any card - REPORT §5 stands verbatim. The one deferred run is FIX-FIRST-1's production
measurement: a CPU read of files outside the worktree (the mangonel/mortar logs and turn records), the
manager's, with the exact commands in REPORT-p0-agent-gaps.md §3.

## Commits in this pass

| Commit | Files | What |
|---|---|---|
| 617f4d1497 | REPORT-p0-agent-gaps.md, tools/measure/agent_gaps.py | INFO-1: the logctx.begin() attribution made precise |
| 29b9acfa6c | tools/measure/agent_gaps.py, tools/test_agent_gaps.py | INFO-2: kind_from_ua's fallback token truncated to 24, test pin added |
| (this) | FIX-REPORT.md | the finding -> what changed or why not map |

House compliance: named-path commits (no git add -A), no git stash, no sub-agents, no questions asked, relative
paths only (the sanctioned venv python the one absolute path), scratch/ for temp files, no attribution lines,
nothing outside the worktree touched.