# C31-03A supplemental verified checksum manifest

This manifest is supplemental and additive: it verifies the C31-03A
evidence as committed at 89fb19d5cfadf1e45974bb3ab3cdc454fa39b97d without
rewriting any historical record. The C31-03A evidence lives in git
(commits 0e478633 + 89fb19d5); no external C31-03A archive directory
existed before this manifest.

Verification method: each file was extracted from the committed blob
(`git show 89fb19d5:<path>`) and SHA-256'd; the working tree was then
hashed and compared — every checksum matches the working tree exactly.

Files (10): C31-03A_WORKING.md, c/tests/qual_c31_acquire.c,
evidence/C31-03A/ANALYSIS.md, BUILD_AND_RUN.md,
economic_reconciliation.json, economic_reconciliation.py,
qual_acquire_asan_run.jsonl, qual_acquire_asan_run.stderr.txt,
qual_acquire_run.jsonl, qual_acquire_run.stderr.txt.

Note: the C31-03A narrative (ANALYSIS.md, working doc) claims 51 checks;
the committed evidence files contain 50 checks. This discrepancy is
preserved and reported, not corrected.
