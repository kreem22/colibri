# C31-02A — Mandatory completion report

Engineering agent: GitHub Copilot coding agent
Actual engineering model ID: Auto (underlying model not exposed)
Provider: GitHub
Runtime / harness: GitHub Copilot app, local repository checkout/worktree,
clang model-free C/Python fixtures
Reasoning mode: Auto
Session: 1a875fed-3158-4d63-9f31-59a958c4e3c5

Assignment: C31-02A — Real-Workload Cooperation Opportunity Mapping
Status: COMPLETE — STOPPED for independent review
Existing evidence sufficiency: Insufficient for eligibility expansion; no
joint ordered per-expert widths and simultaneous residency evidence was found.
Current eligibility findings: first prefix pair only; widths 8--16; mandatory
simultaneous residency; quantization/dimension/kernel/safety restrictions
separate from prototype isolation restrictions.
Observer implementation: Added bounded disabled-by-default
`COLI_C31_OPPORTUNITY_OBS=1` read-only prefill observer.
Shadow-analysis capabilities: current prefix, 1--16 alternatives, adjacent
pairs, symmetric/asymmetric, and snapshot residency in `analyze_c31_opportunity.py`.
Model-free qualification: normal and ASan/UBSan fixtures, canonical references,
shadow fixture, disabled observer and enabled observer checks.
Resource bounds: 64 snapshots, 32 groups/snapshot, 64 KiB scratch cap inherited
from C31, no per-token storage; overflow and truncation reported.
Implementation commit: `e67e918c`
Evidence commit: to be recorded after evidence publication
Actual remote HEAD: pending push and verification
Protected branch continuity: pending push verification; protected refs are not
to be modified or pushed.
Recommended real-model observation: one server launch, canonical mode,
observation switch enabled, exclusive independent campaign directory.
Archive location: to be set in permanent research archive
Remaining limitations: snapshot residency is not guaranteed future residency;
candidate counts are hypothetical and prove no performance gain.
Blocker: Independent review. No model launch or Metal dispatch performed.
