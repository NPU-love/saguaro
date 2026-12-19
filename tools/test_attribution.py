"""tools/test_attribution.py - the A8 attribution lint: no credit or upstream-attribution term creeps back into
the tree outside an allowlist.  Warn-only in A1 - the docs, the launcher and the engine still carry the credits
until A2-A4 clean them - so it reports and passes; ENFORCED below flips it to a failure after A4.

    python -m unittest tools.test_attribution -v
"""
from pathlib import Path
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]

TERMS = ("project maya", "peasant smith", "mw00", "buymeacoffee")

# the notices file, the CHANGELOG's released history, the release notes, the design records, the rename tools and
# this lint all quote the old names on purpose
ALLOWED = ("LICENSES/THIRD-PARTY", "CHANGELOG.md", "docs/release-notes-", "docs/design/",
           "tools/saguaro/rename_", "tools/test_rename_upstream.py", "tools/test_attribution.py")

ENFORCED = False   # warn-only in A1; A8 enforces after A4


def allowed(rel):
    return any(rel == a or rel.startswith(a) for a in ALLOWED)


def scan():
    cmd = ["git", "grep", "-nI", "-i", "-E"]
    for t in TERMS:
        cmd += ["-e", t]
    got = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if got.returncode not in (0, 1):
        raise RuntimeError("git grep failed: " + got.stderr)
    out = []
    for line in got.stdout.splitlines():
        parts = line.split(":", 2)
        if len(parts) < 3:
            continue
        rel, _, content = parts
        if not allowed(rel):
            out.append(f"{rel}: {content.strip()[:120]}")
    return out


class Attribution(unittest.TestCase):
    def test_credits_do_not_creep_back(self):
        findings = scan()
        if ENFORCED:
            self.assertEqual([], findings, "credit terms outside the allowlist:\n" + "\n".join(findings))
        elif findings:
            by_file = {}
            for f in findings:
                rel = f.split(":", 1)[0]
                by_file[rel] = by_file.get(rel, 0) + 1
            print(f"attr-warn: {len(findings)} credit-term line(s) in {len(by_file)} file(s) outside the "
                  f"allowlist (A8 enforces after A4):")
            for rel in sorted(by_file, key=lambda r: (-by_file[r], r)):
                print(f"  {by_file[rel]:3}  {rel}")


if __name__ == "__main__":
    unittest.main()