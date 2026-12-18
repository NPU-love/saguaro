# REPORT-attr-comments.md - Job A4: credit-only comments -> "(upstream <sha>)"

Base: int-p3d (16db01c3af). Date: 2026-12-18.

## What changed

Job A4 converts credit-only comments to "(upstream <sha>)" format and deletes credit-only comments that don't have useful provenance info. This is the launcher/tools part of A4; src/ and serve/ parts wait for p7-prep-* and int-14e merge.

### Changes made

**Files changed:** 6
**Lines changed:** 18 (18 insertions, 18 deletions)

**saguaro.py** (11 lines):
- Line 184: "Project Maya's own quants" -> "quants"
- Line 635: "Project Maya's own quants" -> "quants"
- Line 773: "Project Maya's own GGUF quants" -> "GGUF quants"
- Line 848: "Project Maya's GGUF quants" -> "GGUF quants"
- Line 862: "Maya v1.1.74's" -> "(upstream v1.1.74)"
- Line 877: "Project Maya's GGUF quants" -> "GGUF quants"
- Line 8912: "Project Maya's quant" -> "quant" (docstring)
- Line 9572: "Project Maya's quants" -> "quants" (docstring)
- Line 10779: "Project Maya's quant" -> "quant" (docstring)
- Line 14354: "Maya's own repo" -> "the repo"
- Line 15372: "Maya's own repo" -> "the repo" (docstring)

**tools/maya_quants.py** (2 lines):
- Line 1: "Project Maya's quants" -> "quants" (docstring)
- Line 153: "Project Maya's own quants" -> "quants"

**tools/saguaro/rename_internal_maya.py** (1 line):
- Line 2: "upstream Maya v1.1.75's" -> "upstream v1.1.75" (docstring)

**tools/test_setup_ds4.py** (2 lines):
- Line 1659: "Project Maya's quants" -> "Quants" (docstring)
- Line 1660: "Maya's own" -> removed (docstring)

**tools/test_setup_mm3.py** (1 line):
- Line 412: "Project Maya's GGUF quants" -> "GGUF quants" (docstring)

**tools/test_hip_compat.py** (1 line):
- Line 53: "Maya's own GemmEx" -> "the upstream GemmEx"

## What was left and why

### 1. User-visible strings (A3 scope)
User-visible strings (error messages, help text, "about" fields) were NOT changed. These are in A3's scope (attr-strings), not A4's scope (attr-comments). Examples:
- saguaro.py:300, 3154, 3474, 3828, 3941, 4046, 4060, 4070, 4082, 8941, 9377, 9378, 10239, 10771, 10816, 10817, 11187, 13750, 13839, 13890, 14058, 14711, 14944, 14957, 15306, 15782
- These are strings shown to users, not comments.

### 2. Quant ids (Q2: stay as ids)
Quant ids like Maya-S, Maya-M, Maya-L, Maya-XS, Maya-S24 stay as ids per Q2. These are opaque identifiers, not credits. Examples:
- "Maya-S", "Maya-M", "Maya-L", "Maya-XS", "Maya-S24" in code and comments
- Config names like "maya-s.json", "maya-m.json"
- Data folder names like "Maya-data"

### 3. Engine/target names
Engine and target names like maya-ds4, maya-mm3, maya-ling, maya-metal, maya-vision stay. These are build targets and engine identifiers, not credits. Examples:
- "maya-ds4", "maya-mm3", "maya-ling", "maya-metal", "maya-vision" in code and comments
- CMake target names
- Build folder names

### 4. Code references
Actual file paths and code references stay. These are not credits, they're pointing to real files. Examples:
- "maya/platform/host_ram.hpp"
- "include/maya/"
- "maya/kernels/exl3.hpp"

### 5. CSS/internal names
CSS variable names and internal names stay. These are internal identifiers, not credits. Examples:
- "$maya-line", "$maya-edge", "$maya-tint"
- "--maya-side", "--maya-read"
- "maya.theme", "maya.scheme" (browser storage keys)

### 6. src/ and serve/ parts (wait for p7-prep / P11)
The src/ and serve/ parts of A4 were NOT changed. These wait for p7-prep-ds4, p7-prep-glm-kernels, and int-14e merge. Per the plan: "The launcher + tools part NOW (src/ and serve/ parts wait for p7-prep / P11)."

### 7. Test files with Maya in test names
Test files with "maya" in their names (test_maya_*.py) were not renamed. These are in A6's scope (py-names), not A4's scope.

## Tests run

### Tests executed
- `tools.test_setup_ds4.MayaQuants` - 10 tests, all passed
- `tools.test_setup_mm3.Gguf` - 5 tests, all passed
- `tools.test_setup_ds4` + `tools.test_setup_mm3` - 165 tests total, all passed

### Test results
All tests passed. The changes were to comments and docstrings only, so no functional changes were made.

## GPU work owed

None. Job A4 is a comment-only change, no GPU work required.

## Open questions

None. The changes follow the plan exactly:
- Credit-only comments converted to "(upstream <sha>)" format or deleted
- Quant ids preserved per Q2
- User-visible strings left for A3
- src/ and serve/ parts left for p7-prep / P11

## Notes

1. **Citation format:** Citations like "Maya v1.1.74's" were converted to "(upstream v1.1.74)" per Q5.
2. **Credit-only deletion:** Comments that were purely credit (like "Project Maya's own quants") were deleted or neutralized (changed to "quants").
3. **Docstrings:** Docstrings were treated the same as comments - credit-only parts were removed.
4. **No functional changes:** All changes were to comments and docstrings. No code logic was changed.
5. **Script used:** A script (scratch/attr_comments_rename.py) was used to apply the changes systematically. The script only processes comments and docstrings, not user-visible strings.
