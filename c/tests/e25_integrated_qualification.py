#!/usr/bin/env python3
"""E2.5 — Integrated Deterministic Observer Qualification campaign.

Additive qualification tooling only. It does NOT implement, repair or modify
any observer, recorder, validator, exporter, descriptor, authority pin,
production source or accepted fixture. It composes already accepted interfaces
and reads already accepted, immutable evidence:

  * the accepted exporter CLI (``c30e_cctv_export``) over the two reviewed
    subjects (889-event M5BR1 footage, 17-event independent model-free
    fixture);
  * the accepted read-only independent reconciliation checker
    (``e24d_independent_check``), whose expectations are derived from source
    bytes and reviewed authority inputs, never from the published artifacts;
  * the accepted 17-event frozen-validator C fixture
    (``validate_c30e_cctv_m5br2_fixture.c``), whose drive-time expectation
    plan is a source-pinned constant independent of the footage;
  * the accepted 231-control qualification suite.

It reconciles, in one bounded run from an isolated committed tree:

    independent drive-time expectations
      -> frozen-validator interpretation (normal + fail-fast ASan/UBSan)
      -> retained-subject publication (A/B/C/D) + pinned hashes/identities
      -> independent source/artifact reconciliation (25/25 each subject)
      -> 231-control continuity
      -> protected-path / isolation verification

It also emits the source-grounded Phase-E2 requirement-to-evidence matrix and
the evidence-reuse inventory as machine-readable artifacts consumed by the
E2.5 working record.

Offline, model-free, deterministic. No model launch, Metal dispatch, device
loss, LLDB, network, live service, clock calibration, optimization or new end-
to-end synthetic export subject. No new authority pin is created and subject
admission is not weakened.

Usage: python3 e25_integrated_qualification.py --baseline <sha> --evidence-dir <dir>
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent          # c/tests
REPO = HERE.parent.parent
sys.path.insert(0, str(HERE))

import e24d_campaign as CAMP              # accepted campaign runner (read-only)
import test_c30e_cctv_export_e24d as E    # accepted independent reconciliation
import e24d_independent_check as E24D     # accepted source-grounded checker
import test_c30e_cctv_export as T         # accepted subject/pin bindings (read-only)
import e25r2_dependency_fixture as R2FIX   # focused E2.5R2R1 compiled fixture

# ---------------------------------------------------------------------------
# Pinned constants reused verbatim from accepted E2.4DR1R1 evidence. These are
# references to accepted pins, not new authority pins.
# ---------------------------------------------------------------------------
EXPECTED = CAMP.EXPECTED_HASHES
CONTROL_MODULES = [
    "test_c30e_cctv_export",
    "test_c30e_cctv_export_formats",
    "test_c30e_cctv_export_e24d",
    "test_c30e_cctv_export_e24dr1",
]
CONTROL_COUNT = 231
EXPECTED_CLASSIFICATION = {"889": "INDETERMINATE", "17": "COMPLETE_FOR_PROFILE"}
EXPECTED_MASK = {"889": 9, "17": 0}
EXPECTED_RECORDS = {"889": 889, "17": 17}
EXPECTED_HISTORICAL = {"889": 6, "17": 0}

# Protected sources whose bytes must equal the authorized baseline exactly.
PROTECTED_FILES = [
    "c/c30e_cctv_observer.c", "c/c30e_cctv_observer.h",
    "c/c30e_cctv_capture.c", "c/c30e_cctv_capture.h",
    "c/c30e_cctv_validator.c", "c/c30e_cctv_validator.h",
    "c/qwen36.c", "c/backend_metal.mm", "c/Makefile",
    "c/tests/e24d_campaign.py", "c/tests/e24d_independent_check.py",
    "c/tests/test_c30e_cctv_export.py",
    "c/tests/test_c30e_cctv_export_formats.py",
    "c/tests/test_c30e_cctv_export_e24d.py",
    "c/tests/test_c30e_cctv_export_e24dr1.py",
    "c/tests/validate_c30e_cctv_m5br2_fixture.c",
    "c/tests/c30e_cctv_export_descriptors/c30e-cctv-v1-arm64-darwin-logical.json",
    "c/tests/c30e_cctv_export_descriptors/bindings.json",
]
# The only tracked paths E2.5 may add/change relative to the baseline at the
# tested implementation commit (evidence and handover arrive in the later
# evidence-only publication commit and are written by the tool at run time).
AUTHORIZED_NEW_FILES = {
    "c/tests/e25_integrated_qualification.py",
    "c/tests/test_c30e_cctv_export_e25r1.py",
    "c/tests/test_c30e_cctv_export_e25r2.py",
    "c/tests/e25r2_dependency_fixture.py",
    "c/tests/test_c30e_cctv_e25r2.c",
    "docs/experiments/C30E_E2_5R1_WORKING.md",
    "docs/experiments/C30E_E2_5R2_WORKING.md",
    "docs/experiments/C30E_E2_5R2R1_WORKING.md",
    "docs/experiments/C30E_RESOURCE_ELIGIBILITY_ARCHITECTURE_DECISION.md",
    "docs/experiments/C30E_E2_6A_SCOPE_ACCEPTANCE_RECORD.md",
    "docs/sessions/COLIBRI_SESSION_HANDOVER.md",
}
EVIDENCE_ROOT = "docs/experiments/evidence/C30E_E2_6A/"


def authorized_path(path: str) -> bool:
    return path in AUTHORIZED_NEW_FILES or path.startswith(EVIDENCE_ROOT)

# ---------------------------------------------------------------------------
# Source-grounded Phase-E2 requirement-to-evidence matrix. Each row names the
# master Phase E2 / D1-D4 obligation, its source/contract binding, the exact
# accepted evidence binding, and one qualification tier.
# ---------------------------------------------------------------------------
QUALIFIED_ACCEPTED = "QUALIFIED_BY_ACCEPTED_EVIDENCE"
QUALIFIED_NEW = "QUALIFIED_BY_NEW_INTEGRATED_FIXTURE"
QUALIFIED_COMPONENT = "QUALIFIED_BY_COMPONENT_LEVEL_DETERMINISTIC_FIXTURE"
PROFILE_LIMIT = "EXPLICIT_SUPPORTED_PROFILE_LIMITATION"
DEFERRED_RUNTIME = "DEFERRED_TO_AUTHORIZED_RUNTIME_GATE"
DEFERRED_ORCHESTRATION = "DEFERRED_TO_FUTURE_ORCHESTRATION_GATE"
BLOCKED = "BLOCKED_UNSUPPORTED_MANDATORY_OBLIGATION"
AUTHORIZED_FUTURE_ORCHESTRATION_DEFERRALS = {"A04"}

REQUIREMENTS = [
    # A. CPU execution and logical task relationships
    dict(id="A01", area="A", requirement="CPU-only execution and logical CPU adapter observation",
         source="C30E_CPU_METAL_EXECUTION_SURVEILLANCE.md §§1,5; E2.3 plan §§2,6",
         evidence="typed CPU camera fixtures (M1/M4), C30d r2 19-region ledger, M5BR2 OFF/ON matched outputs",
         tier=QUALIFIED_ACCEPTED, note="Offline/logical scope; actual production CPU execution is E3."),
    dict(id="A02", area="A", requirement="Known dependency chain (observed + inferred source edges)",
         source="C30E_PREINSTALLATION_OBSERVER_CONTRACT.md §2 row at line 90; E0 capability map lines 742-745",
         evidence="E2.5R2R1 component-level deterministic fixture c/tests/test_c30e_cctv_e25r2.c: independently declared controlled plan; accepted recorder preserves TASK lifecycle and observed DATA EDGE 10->20; accepted frozen validator qualifies RELATIONSHIP against that plan. Missing EDGE, shared-parent and temporal-order counterexamples establish that neither containment nor order redefines dependency.",
         tier=QUALIFIED_COMPONENT, note="Component-level recorder/validator qualification only. The accepted descriptor's empty source_rule policy still refuses EDGE end-to-end export; no production emitter or retained production dependency chain is claimed."),
    dict(id="A03", area="A", requirement="Independent ready pair classification (ready vs eligible vs assigned)",
         source="C30E_PREINSTALLATION_OBSERVER_CONTRACT.md §2 row at line 90; E0 capability map lines 742-745",
         evidence="E2.5R2R1 component-level deterministic fixture c/tests/test_c30e_cctv_e25r2.c independently declares and reconciles: two independent tasks both READY before assignment; one becomes ASSIGNED+BEGIN while the other remains READY. Separate scenarios preserve CREATED without READY and ASSIGNMENT without READY without inferring missing readiness.",
         tier=QUALIFIED_COMPONENT, note="Qualifies explicit READY/ASSIGNED/BEGIN preservation at component tier. It does not claim production readiness detection or scheduling intelligence; creation and eligibility do not imply readiness."),
    dict(id="A04", area="A", requirement="Resource-ineligible independent work",
         source="C30E_PREINSTALLATION_OBSERVER_CONTRACT.md §2 row at line 90 and readiness/resource distinction at lines 178-187",
         evidence="AUTHORIZED SCOPE AMENDMENT: independent architectural review accepted Option C and formally deferred A04 from the current supported E2 qualification scope to a future computational orchestration gate. This is not qualification, removal, or waiver. The original obligation remains mandatory within that future gate and must be discharged before any resource-aware scheduling or optimization claim that depends on it.",
         tier=DEFERRED_ORCHESTRATION, note="Deferred mandatory obligation A04: named independently READY tasks; resource-specific eligibility; authoritative eligibility/refusal reasons; distinction from current availability; task-bound identity and policy authority; decision before assignment/dispatch; missing decisions UNAVAILABLE; independent recorder/validator/exporter qualification; bounded event/resource accounting; authorized runtime verification. No implementation is authorized here."),
    dict(id="A05", area="A", requirement="OpenMP barrier and uneven worker completion",
         source="E2.3 plan C6; preinstallation contract §4",
         evidence="C30d worker-body/team summaries; M4 19-region fixture; barrier/OS-scheduled fields",
         tier=PROFILE_LIMIT, note="Only elapsed body summaries; barrier wait and scheduled time UNAVAILABLE; no capacity-body inference."),
    dict(id="A06", area="A", requirement="Opaque Accelerate execution boundaries",
         source="Preinstallation contract §4; C30d SGEMM accounting; E2.4 contract F3/F4",
         evidence="C30d pre_attn_sgemm team=1/workers=0/body=0 opaque envelope; E2.4 export",
         tier=PROFILE_LIMIT, note="External-pool envelope, not OMP topology; no invented worker identity."),
    dict(id="A07", area="A", requirement="Parent/child no-double-counting",
         source="C30e master §4 trace contract; preinstallation contract §1 conservation",
         evidence="E2.2e CONSERVATION; M5BR2 parents 4->3,5->4,6->5; E2.4 six-layer coverage",
         tier=QUALIFIED_ACCEPTED, note="Envelopes and subsets mutually exclusive in top-level sums."),
    dict(id="A08", area="A", requirement="Stable task, request and forward identity",
         source="C30e master §4 identity; E2.3 plan §2.3",
         evidence="M2 identity/sequence fixtures; E2.2b/E2.2f; E2.4 25/25 record_ref reconciliation",
         tier=QUALIFIED_ACCEPTED, note="Identity stability verified from source bytes, not artifact agreement."),

    # B. GPU execution and fallback
    dict(id="B01", area="B", requirement="Eligible S=1 synchronous Metal shape",
         source="C30e master §3 source map; preinstallation contract §5.1",
         evidence="M5A retained genuine model-free Metal GEMV; M4 stub GEMV integrated scenarios",
         tier=QUALIFIED_ACCEPTED, note="Stub is not genuine Metal; M5A is genuine model-free execution evidence."),
    dict(id="B02", area="B", requirement="Supported and unsupported S>1 shapes",
         source="C30e master §3; E1 ordinary profile S=1/S=2 gathered",
         evidence="M2/M4 gathered multi and refusal fixtures; E1 accepted gathered multi",
         tier=QUALIFIED_ACCEPTED, note="Normal speculation gate preserved; controlled verify is E3/separate."),
    dict(id="B03", area="B", requirement="GEMV and MULTI lifecycle distinctions",
         source="E2.3 plan C7/C8; E2.4 contract F7",
         evidence="M4 integrated GEMV/MULTI; retained 29 GEMV + 3 MULTI admitted commands",
         tier=QUALIFIED_ACCEPTED, note="Per-dispatch MULTI chains remain UNAVAILABLE."),
    dict(id="B04", area="B", requirement="Backend initialization refusal",
         source="E2.3 plan C0 gates; lifecycle fixture init-fail",
         evidence="accepted lifecycle init-fail/alloc-fail; M2 early-refusal",
         tier=QUALIFIED_ACCEPTED, note="Observation failure never fails inference."),
    dict(id="B05", area="B", requirement="Range, admission and resource refusal",
         source="Preinstallation contract §1; D1/D3; E2.3 plan §6.5",
         evidence="M2R1 early-refusal x4, M2R2 publication-registration safety, E2.2 resource controls",
         tier=QUALIFIED_ACCEPTED, note=""),
    dict(id="B06", area="B", requirement="Explicit CPU fallback",
         source="Preinstallation contract §5.1; D4",
         evidence="M2 partial-batch-fallback; M4 caller fallback; E2.4 GPU_DISCARDED/CPU_RECOMPUTED states",
         tier=QUALIFIED_ACCEPTED, note="Silent fallback is never counted as a Metal result."),
    dict(id="B07", area="B", requirement="Partial GPU work then CPU recomputation",
         source="E2.3 plan C7; preinstallation contract §1",
         evidence="M2 disposition-proven-abandonment/partial-then-consume; M4 integrated refusal",
         tier=QUALIFIED_ACCEPTED, note="CPU recomputation is a distinct child, not success of the refused attempt."),
    dict(id="B08", area="B", requirement="Completed but unpublished work",
         source="E2.3 plan C8; E2.4 contract §6.5",
         evidence="M4 m4-integrated-error/unpublished; E2.4 PUBLISHED state kept separate from COMPLETED",
         tier=QUALIFIED_ACCEPTED, note="Completion is not publication; publication is not consumption."),
    dict(id="B09", area="B", requirement="Published but discarded work",
         source="E2.3 plan C8; E2.4 contract §6.5",
         evidence="M4 discarded settlement; E2.4 GPU_DISCARDED state and settlement counts",
         tier=QUALIFIED_ACCEPTED, note="Settlement is an observed fact, not a completion inference."),
    dict(id="B10", area="B", requirement="Terminal error and cleanup",
         source="Preinstallation contract §5; E2.3 plan C10",
         evidence="M4 error-terminal/other-terminal (typed/injected); E2.4 ERROR state code",
         tier=QUALIFIED_ACCEPTED, note="Real physical device loss is UNTESTED, fail closed; not provoked."),
    dict(id="B11", area="B", requirement="Missing, duplicate, misattributed and out-of-order command identities",
         source="C30e master §4 validator failure semantics; E2.2b/E2.2f",
         evidence="M2 duplicate-settle/wrong-quantity/stale-token-forward; E2.4DR1 F01 eight mutations",
         tier=QUALIFIED_ACCEPTED, note="Async collector order need not equal causal order; sequence/edges govern."),
    dict(id="B12", area="B", requirement="Per-command vs per-slice accounting",
         source="D3; preinstallation contract §1 conservation; E2.4 contract F7",
         evidence="M2R2 publication-registration validation; E2.4 MULTI per-slice reconciliation 25/25",
         tier=QUALIFIED_ACCEPTED, note="Per-dispatch chains UNAVAILABLE; aggregate equality is not sufficient."),

    # C. Recorder and evidence integrity
    dict(id="C01", area="C", requirement="Ring overflow and bounded admission",
         source="E2.3 plan §2.2; E2.4 contract F6; E2.4 contract §5 coverage separation",
         evidence="Bounded admission: E2.1 in-flight guard; M4 cap-16/two-forward; E2.4 965-record boundary control. Distinct coverage obligation: accepted ConservationFactsControls.test_03_nonzero_stats_do_not_produce_a_conservation_verdict (c/tests/test_c30e_cctv_export_e24dr1.py:933-955) proves capture-cap/resource counters do not alone establish missing/lost admitted evidence; c/tests/c30e_cctv_export/model.py:239-245 distinguishes operations outside admission (UNOBSERVED) from missing/lost admitted evidence (NOT_ESTABLISHED_BY_EXPORTER).",
         tier=QUALIFIED_ACCEPTED, note="64 MiB aggregate ceiling preserved; a cap hit does not by itself prove admitted evidence loss. Operations outside admission remain UNOBSERVED; missing/lost admitted evidence remains NOT_ESTABLISHED_BY_EXPORTER."),
    dict(id="C02", area="C", requirement="Missing records and sequence gaps",
         source="E2.2 validator contract; E2.3 plan §6.2",
         evidence="E2.2 sequence/loss controls; E2.4DR1 F03 Q08 missing-endpoint fixture",
         tier=QUALIFIED_ACCEPTED, note="Missing endpoint stays missing; no invented parent."),
    dict(id="C03", area="C", requirement="Missing clock qualification",
         source="Preinstallation contract §3; E2.4 contract §6.3",
         evidence="E2.4 trace export refusal (CLOCK_QUALIFICATION_REQUIRED); GPU timing UNAVAILABLE",
         tier=QUALIFIED_ACCEPTED, note="Reservation timestamp is not operation time; no CPU/GPU overlap claim."),
    dict(id="C04", area="C", requirement="Invalid or unavailable counters",
         source="C30e master §3 counter rules; E2.4 contract F3/F5",
         evidence="E2.2f counter validation; E2.4DR1 F03 Q10 conservation raw counters",
         tier=QUALIFIED_ACCEPTED, note="Invalid counter is unavailable, never zero."),
    dict(id="C05", area="C", requirement="Cancellation and rollback boundaries",
         source="E2.3 plan C10; q36_spec_rollback",
         evidence="accepted lifecycle cancel/stop cases; typed abort/cancel; source-placement verifiers",
         tier=QUALIFIED_ACCEPTED, note="Cancelled forward is not fully observed/complete."),
    dict(id="C06", area="C", requirement="Immutable finalized evidence",
         source="E2.4 contract §4 atomic publication and immutability",
         evidence="E2.4 atomic publication campaign; E2.4DR1R1 immutable inputs; pinned hashes",
         tier=QUALIFIED_ACCEPTED, note="Failure leaves no published target or staging residue."),
    dict(id="C07", area="C", requirement="Drop and conservation accounting",
         source="E2.2e CONSERVATION; preinstallation contract §1",
         evidence="E2.2e conservation; validator stats; E2.4 raw counters with no exporter verdict",
         tier=QUALIFIED_ACCEPTED, note="Balanced counters alone never establish completeness."),
    dict(id="C08", area="C", requirement="Observer-disabled noninterference",
         source="E2.3 plan §6.1; M5BR2 F10",
         evidence="M5BR2 matched OFF/ON identical bytes and E1 accounting; lifecycle off cases; execution-boundary audit",
         tier=QUALIFIED_ACCEPTED, note="Real production noninterference and overhead are E3."),
    dict(id="C09", area="C", requirement="Privacy and protected-source preservation",
         source="R3b egress; E2.4 contract §5 forbidden inputs",
         evidence="R3b privacy qualification; E2.4 privacy audit; protected-path verification",
         tier=QUALIFIED_ACCEPTED, note="Forbidden inputs are never opened; no raw payload/secret in evidence."),

    # D. Logical Qwen KV observation
    dict(id="D01", area="D", requirement="Actual API invocation vs logical CPU operation",
         source="E2.3 plan C3; preinstallation contract §2 KV row",
         evidence="typed attention/KV fixtures; C30d attention ledger; E2.2f CPU qualification",
         tier=QUALIFIED_ACCEPTED, note="CPU memcpy does not prove GPU semantic compatibility. No new runtime KV observation added."),
    dict(id="D02", area="D", requirement="Phase, shape and semantic eligibility",
         source="E2.3 plan C2/C3; M2-F01 eligibility",
         evidence="M2-F01 eligibility matrix; typed phase fixtures; M5BR2 phase/task plan",
         tier=QUALIFIED_ACCEPTED, note="S>1 can be mux decode, not necessarily verify."),
    dict(id="D03", area="D", requirement="Explicitly unsupported or unavailable observations",
         source="E2.3 plan C3/C8; master deferred GPU KV",
         evidence="standalone GPU KV write/clear refusal; E2.4 fixed limitation set",
         tier=QUALIFIED_ACCEPTED, note="GPU KV execution remains unsupported/unavailable."),
    dict(id="D04", area="D", requirement="No manufactured GPU KV eligibility",
         source="E2.4 contract §6.3/§6.7",
         evidence="E2.4 25/25 reconciliation; no fabricated GPU timing/SCHEDULED/KV facts",
         tier=QUALIFIED_ACCEPTED, note="No new runtime KV observations in this offline assignment."),

    # D1-D4 capability obligations (preinstallation contract §5.1)
    dict(id="D1", area="D1-D4", requirement="D1 bounded page-aligned zero-copy views and lease lifetime",
         source="Preinstallation contract §5.1; E2.3 plan C9",
         evidence="E1 accepted D1 registration/lease fixtures; source-placement verifiers",
         tier=QUALIFIED_ACCEPTED, note="E1 machinery scope; not a new runtime claim."),
    dict(id="D2", area="D1-D4", requirement="D2 supported gathered multi-row chunks",
         source="Preinstallation contract §5.1",
         evidence="M2/M4 multi-one-slice/many-slices/mixed; E1 gathered multi",
         tier=QUALIFIED_ACCEPTED, note=""),
    dict(id="D3", area="D1-D4", requirement="D3 gathered multi-dispatch, one-command complete output",
         source="Preinstallation contract §5.1; E2.3 plan C8",
         evidence="M2/M4 multi-dispatch one-command cases; E2.4 MULTI per-slice reconciliation",
         tier=QUALIFIED_ACCEPTED, note="Per-dispatch chains UNAVAILABLE."),
    dict(id="D4", area="D1-D4", requirement="D4 per-matrix guard/refusal and full CPU fallback",
         source="Preinstallation contract §5.1",
         evidence="M2R1 early-refusal; M4 full refusal taxonomy; E2.4 refusal states",
         tier=QUALIFIED_ACCEPTED, note=""),

    # E2.5 integrated cross-component obligations (newly exercised here)
    dict(id="I01", area="INTEGRATED", requirement="Independent drive-time expectation -> frozen-validator interpretation",
         source="validate_c30e_cctv_m5br2_fixture.c (source-pinned expectation plan)",
         evidence="E2.5 frozen-validator fixture, normal + fail-fast ASan/UBSan",
         tier=QUALIFIED_NEW, note="Expectations are a source constant, not derived from footage."),
    dict(id="I02", area="INTEGRATED", requirement="Recorder events + final stats + identity/lifecycle + conservation reconciled to a frozen-validator classification",
         source="E2.2f validator v7/v6/v6; E2.3 plan §6",
         evidence="E2.5 frozen-validator fixture + retained stats/manifest + exported representation",
         tier=QUALIFIED_NEW, note="Uses accepted interfaces; component-tier reconciliation on retained subject."),
    dict(id="I03", area="INTEGRATED", requirement="Exported representation (A/B/C/D) independently reconciled to source bytes on retained subjects",
         source="E2.4DR1R1 independent checker 25/25 per subject",
         evidence="E2.5 integration reconciliation (25/25 each), eight hashes, two identities",
         tier=QUALIFIED_NEW, note="Pinned exporter subjects only; no new pin or weakened admission."),
    dict(id="I04", area="INTEGRATED", requirement="Full chain qualified from an isolated committed tree with protected paths unchanged",
         source="E2.4DR1R1 commit-binding authority",
         evidence="E2.5 baseline verification, protected-path verification, isolated-tree run",
         tier=QUALIFIED_NEW, note="Tested implementation commit recorded separately from evidence publication."),
    dict(id="I05", area="INTEGRATED", requirement="231-control continuity (no accepted control reopened or duplicated)",
         source="E2.4DR1R1 accepted 231-control inventory",
         evidence="E2.5 control rerun: 231 tests, 0 failures/errors/skips",
         tier=QUALIFIED_NEW, note="Counts unchanged; no large historical campaign rerun."),

    # Explicit deferred / unavailable obligations (not claimed satisfied offline)
    dict(id="E01", area="DEFERRED", requirement="Actual production CPU/Metal execution and effective path at this baseline",
         source="Preinstallation contract §6; E2.3 plan §6 E3 gate",
         evidence="No offline fixture is promoted to a production execution guarantee",
         tier=DEFERRED_RUNTIME, note="Requires separately authorized E3 runtime qualification."),
    dict(id="E02", area="DEFERRED", requirement="GPU device intervals, qualified GPU clock error, SCHEDULED state, CPU/GPU overlap",
         source="Preinstallation contract §3; E2.4 contract §6.3",
         evidence="Trace export refused CLOCK_QUALIFICATION_REQUIRED",
         tier=DEFERRED_RUNTIME, note="Clock-domain conversion not qualified; no cross-lane claim."),
    dict(id="E03", area="DEFERRED", requirement="Whole-request coverage and full numerical/KV/recurrent-state/token equivalence",
         source="E2.4 contract F7/F10; E2.4DR1R1 limitations",
         evidence="3,902 E1 commands distinct from 32 camera-admitted commands",
         tier=DEFERRED_RUNTIME, note="Whole-request coverage UNAVAILABLE; not established offline."),
    dict(id="E04", area="DEFERRED", requirement="Barrier wait, OS scheduled time, physical core residency, per-dispatch MULTI chains",
         source="E2.3 plan C6/C8; preinstallation contract §4",
         evidence="Accepted schema has no qualified fields for these dimensions",
         tier=PROFILE_LIMIT, note="UNAVAILABLE dimensions under the accepted profile."),
    dict(id="E05", area="DEFERRED", requirement="Critical-path eligibility and recoverable-time eligibility",
         source="E2.4 contract §6.3/§6.7; handover resume card",
         evidence="UNKNOWN unconditionally in every accepted result",
         tier=PROFILE_LIMIT, note="Never derived from a descriptive or truncated trace."),
    dict(id="E06", area="DEFERRED", requirement="Real Metal driver Error / device loss",
         source="Preinstallation contract §5.2; E2.3 plan §6.1",
         evidence="Typed/injected terminal fixtures only; real loss untested, fail closed",
         tier=PROFILE_LIMIT, note="Not provoked by an offline fixture."),
]

# Evidence reused, with justification (no rerun of large historical campaigns).
REUSE = [
    dict(evidence="Recorder lifecycle/resource fixtures (E2.1, M0)",
         disposition=QUALIFIED_ACCEPTED, reason="Owner/registration/collector/lifecycle and bounded admission already accepted; reused, not rerun."),
    dict(evidence="Frozen validator controls (E2.2e/E2.2f)",
         disposition=QUALIFIED_ACCEPTED, reason="Contract v7/profile v6/provenance v6 classification authority; reused verbatim."),
    dict(evidence="Typed computational camera controls (E2.3c1-Q/M4/M4R1)",
         disposition=QUALIFIED_ACCEPTED, reason="Phase/layer/attention/DeltaNet/MoE/source-placement controls already accepted."),
    dict(evidence="Qwen logical and CPU adapter qualification",
         disposition=QUALIFIED_ACCEPTED, reason="Logical CPU observation qualified; no new runtime KV added."),
    dict(evidence="Accepted Metal stub integration controls (M2/M4)",
         disposition=QUALIFIED_ACCEPTED, reason="Caller/backend boundary qualified with stub; stub is explicitly not genuine Metal."),
    dict(evidence="M4/M4R1 qualification",
         disposition=QUALIFIED_ACCEPTED, reason="Integrated camera/validator/refusal taxonomy accepted."),
    dict(evidence="Retained M5A genuine model-free Metal evidence",
         disposition=QUALIFIED_ACCEPTED, reason="Genuine model-free Metal execution evidence; retained, not treated as a new execution."),
    dict(evidence="Retained M5BR1/M5BR2 bounded observation evidence",
         disposition=QUALIFIED_ACCEPTED, reason="889 INDETERMINATE mask 9 and 17 COMPLETE_FOR_PROFILE retained; six historical attestations non-overriding."),
    dict(evidence="Accepted E2.4A-D qualification",
         disposition=QUALIFIED_ACCEPTED, reason="Exporter A/B/C/D, hashes, identities and 25/25 reconciliation reused; 231 controls re-run only for continuity."),
]

DEFERRED = [
    dict(obligation="A04: resource-ineligible independent work with named READY task and task-bound resource-eligibility decision",
         disposition=DEFERRED_ORCHESTRATION,
         reason="Independently authorized E2.6A scope amendment accepts Option C and defers the original mandatory obligation to a future computational orchestration gate; not qualification, removal, or waiver."),
    dict(obligation="Actual production CPU/Metal execution and effective path at this baseline",
         disposition=DEFERRED_RUNTIME, reason="E3 runtime qualification; offline fixtures do not certify production execution."),
    dict(obligation="GPU device intervals, qualified GPU clock error, SCHEDULED state, CPU/GPU overlap",
         disposition=DEFERRED_RUNTIME, reason="Clock-domain conversion not qualified; trace export remains CLOCK_QUALIFICATION_REQUIRED."),
    dict(obligation="Whole-request coverage, full numerical/KV/recurrent-state equivalence, token identity",
         disposition=DEFERRED_RUNTIME, reason="3,902 E1 commands differ from 32 camera-admitted commands; not established offline."),
    dict(obligation="Barrier wait, OS scheduled time, physical core residency, per-dispatch MULTI chains",
         disposition=PROFILE_LIMIT, reason="Unavailable dimensions under the accepted schema/profile."),
    dict(obligation="Critical-path eligibility and recoverable-time eligibility",
         disposition=PROFILE_LIMIT, reason="UNKNOWN unconditionally in this contract."),
    dict(obligation="Real Metal driver Error / device loss",
         disposition=PROFILE_LIMIT, reason="Untested, fail closed; not provoked by an offline fixture."),
]


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------
def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    return sha256_bytes(path.read_bytes())


def git(*args: str) -> str:
    proc = subprocess.run(["git", "-C", str(REPO), *args],
                          capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        raise RuntimeError("git %s failed: %s" % (" ".join(args), proc.stderr.strip()))
    return proc.stdout.strip()


def write_json(path: Path, obj) -> None:
    path.write_text(json.dumps(obj, indent=1, sort_keys=True) + "\n", encoding="utf-8")


def verify_baseline(expected: str) -> dict:
    local = git("rev-parse", "HEAD")
    tracking = git("rev-parse", "fork/feature-C30E-CCTV")
    proc = subprocess.run(["git", "-C", str(REPO), "ls-remote", "fork",
                           "refs/heads/feature-C30E-CCTV"],
                          capture_output=True, text=True, check=False)
    remote = proc.stdout.split()[0] if proc.stdout.split() else ""
    ancestor = subprocess.run(
        ["git", "-C", str(REPO), "merge-base", "--is-ancestor", expected, "HEAD"],
        capture_output=True, check=False).returncode == 0
    branch = git("rev-parse", "--abbrev-ref", "HEAD")
    tracked_dirty = git("status", "--porcelain", "--untracked-files=no")
    committed = (local == tracking == remote and not tracked_dirty)
    return {
        "authorized_baseline": expected,
        "local_head": local, "tracking_ref": tracking,
        "actual_remote_head": remote, "branch": branch,
        "heads_agree": local == tracking == remote,
        "tracked_worktree_clean": not bool(tracked_dirty),
        "baseline_is_ancestor": ancestor,
        "implementation_commit_bound": committed,
        "all_match": bool(committed and ancestor),
    }


def verify_protected(baseline: str) -> dict:
    """Protected sources byte-identical to baseline; changed tracked paths
    limited to the authorized new E2.5 files."""
    file_status = {}
    for rel in PROTECTED_FILES:
        at_base = subprocess.run(["git", "-C", str(REPO), "show", "%s:%s" % (baseline, rel)],
                                 capture_output=True, check=False)
        cur = (REPO / rel).read_bytes() if (REPO / rel).exists() else None
        same = at_base.returncode == 0 and cur is not None and at_base.stdout == cur
        file_status[rel] = {"identical_to_baseline": same,
                            "sha256": sha256_bytes(cur) if cur is not None else None}
    changed = git("diff", "--name-only", baseline).splitlines()
    changed = [c for c in changed if c]
    outside = sorted(p for p in changed if not authorized_path(p))
    return {
        "protected_files": file_status,
        "all_protected_identical": all(v["identical_to_baseline"] for v in file_status.values()),
        "changed_tracked_paths": sorted(changed),
        "changed_paths_outside_authorized_scope": outside,
        "scope_respected": not outside,
    }


def qualify_control_authority(payload: dict, status: dict[str, str],
                              inventory: dict[str, list[str]]) -> dict:
    """Qualify controls through the accepted E2.4DR1R1 fail-closed interfaces."""
    required = CAMP.required_controls_outcome(status, inventory)
    complete = (payload.get("exit_status") == 0
                and payload.get("tests_run") == CONTROL_COUNT
                and payload.get("failures") == 0
                and payload.get("errors") == 0
                and payload.get("skipped") == 0
                and required.get("required_controls") == CONTROL_COUNT
                and required.get("complete") is True)
    return {
        "authority": "accepted E2.4DR1R1 e24d_campaign.run_controls + "
                     "required_control_inventory + required_controls_outcome",
        "command": payload.get("command"),
        "exit_status": payload.get("exit_status"),
        "tests_run": payload.get("tests_run"),
        "expected_tests": CONTROL_COUNT,
        "failures": payload.get("failures", 0),
        "errors": payload.get("errors", 0),
        "skipped": payload.get("skipped", 0),
        "required_controls": required,
        "ok": complete,
    }


def run_controls() -> dict:
    """Run the accepted E2.4DR1R1 control authority unchanged.

    The accepted campaign runner emits the exact outcome per declared control;
    the accepted static required inventory and fail-closed completeness verdict
    decide qualification.  E2.5R1 does not parse unittest prose or duplicate
    qualification infrastructure.
    """
    with tempfile.TemporaryDirectory(prefix="e25r1-controls-") as td:
        payload, status = CAMP.run_controls(Path(td))
        inventory = CAMP.required_control_inventory()
    return qualify_control_authority(payload, status, inventory)


def phase_verdict(checks: dict, mandatory_blockers: list[str],
                  evidence_integrity_ok: bool,
                  future_orchestration_deferrals: list[str] | None = None) -> dict:
    """Fail-closed verdict authority for campaign and technical phase.

    Campaign execution is distinct from technical qualification. Independent
    acceptance is outside this tool's authority and is never self-asserted.
    Only the independently authorized A04 future-orchestration deferral is
    recognized; an arbitrary deferral cannot remove a mandatory blocker.
    """
    campaign_execution_success = bool(checks) and all(checks.values())
    deferrals = set(future_orchestration_deferrals or [])
    unauthorized_deferrals = sorted(deferrals -
                                    AUTHORIZED_FUTURE_ORCHESTRATION_DEFERRALS)
    effective_blockers = sorted(set(mandatory_blockers) | set(unauthorized_deferrals))
    mandatory_requirements_satisfied = not effective_blockers
    technical_phase_qualified = (campaign_execution_success and
                                  evidence_integrity_ok and
                                  mandatory_requirements_satisfied)
    technical_verdict = ("CURRENT_SUPPORTED_E2_SCOPE_QUALIFIED"
                         if technical_phase_qualified else "NOT_QUALIFIED")
    return {
        "campaign_execution_success": campaign_execution_success,
        "evidence_integrity_ok": bool(evidence_integrity_ok),
        "mandatory_requirement_disposition": (
            "CURRENT_SCOPE_SATISFIED_WITH_AUTHORIZED_A04_DEFERMENT"
            if mandatory_requirements_satisfied and "A04" in deferrals else
            ("SATISFIED" if mandatory_requirements_satisfied else "BLOCKED")),
        "remaining_mandatory_blockers": effective_blockers,
        "authorized_future_orchestration_deferrals": sorted(deferrals),
        "unauthorized_future_orchestration_deferrals": unauthorized_deferrals,
        "technical_phase_qualified": technical_phase_qualified,
        "technical_phase_verdict": technical_verdict,
        "full_project_readiness": "UNESTABLISHED",
        "future_orchestration_eligibility": "UNESTABLISHED",
        "eligible_for_independent_review": (campaign_execution_success and
                                            evidence_integrity_ok),
        "independent_acceptance": "NOT_ASSESSED_BY_CAMPAIGN",
    }


def run_e25r2_compiled_configs() -> dict:
    """Compile and execute every focused fixture scenario in normal and
    fail-fast ASan/UBSan configurations, retaining actual commands/statuses."""
    results = {}
    with tempfile.TemporaryDirectory(prefix="e25r2r1-compiled-") as td:
        root = Path(td)
        for name, sanitizers in (("normal", False), ("failfast_asan_ubsan", True)):
            compile_cmd = R2FIX.compile_command(sanitizers)
            build = subprocess.run(compile_cmd, cwd=str(REPO), capture_output=True,
                                   text=True, check=False)
            scenario_results = []
            if build.returncode == 0:
                binary = Path(compile_cmd[compile_cmd.index("-o") + 1])
                env = dict(os.environ)
                if sanitizers:
                    env["ASAN_OPTIONS"] = "halt_on_error=1:abort_on_error=1:detect_leaks=0"
                    env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
                for scenario in R2FIX.PLANS:
                    output = root / f"{name}-{scenario}.bin"
                    cmd = [str(binary), scenario, str(output)]
                    proc = subprocess.run(cmd, cwd=str(REPO), capture_output=True,
                                          text=True, check=False, env=env)
                    scenario_results.append({"scenario": scenario, "command": cmd,
                                             "exit_status": proc.returncode,
                                             "stdout": proc.stdout.strip(),
                                             "validator_result": json.loads(proc.stdout.strip()),
                                             "stderr": proc.stderr.strip()})
            results[name] = {
                "compile_command": compile_cmd,
                "compile_exit_status": build.returncode,
                "compile_stderr": build.stderr.strip(),
                "scenarios": scenario_results,
                "ok": build.returncode == 0 and len(scenario_results) == len(R2FIX.PLANS)
                      and all(r["exit_status"] == 0 for r in scenario_results),
            }
    return {"configs": results,
            "ok": all(r["ok"] for r in results.values())}


def run_e25r2_controls() -> dict:
    """Run the focused E2.5R2 component qualification controls."""
    proc = subprocess.run(
        [sys.executable, "-m", "unittest", "test_c30e_cctv_export_e25r2"],
        cwd=str(HERE), capture_output=True, text=True, check=False)
    return {
        "command": "python3 -m unittest test_c30e_cctv_export_e25r2",
        "exit_status": proc.returncode,
        "ok": proc.returncode == 0,
        "stderr_tail": proc.stderr.strip().splitlines()[-6:],
    }


def run_focused_controls() -> dict:
    """Run the bounded E2.5R1 integration controls in a fresh child process.

    This is separate from the accepted 231-control authority: its exit status
    is recorded, but it cannot replace or add to the accepted inventory.
    """
    proc = subprocess.run(
        [sys.executable, "-m", "unittest", "test_c30e_cctv_export_e25r1"],
        cwd=str(HERE), capture_output=True, text=True, check=False)
    return {
        "command": "python3 -m unittest test_c30e_cctv_export_e25r1",
        "exit_status": proc.returncode,
        "ok": proc.returncode == 0,
        "stderr_tail": proc.stderr.strip().splitlines()[-6:],
    }


def reconcile_subjects() -> dict:
    """Accepted exporter over pinned subjects + independent source-grounded
    reconciliation. All work in disposable temp dirs; no evidence copied."""
    results = {}
    for subject in ("889", "17"):
        with tempfile.TemporaryDirectory(prefix="e25-reconcile-" + subject + "-") as td:
            work = Path(td)
            child, exit_status, _ = CAMP.run_child_export(subject, work)
            recon = E.independent_reconcile(subject, work, work / "out")
            expected = EXPECTED[subject]
            hashes_ok = all(child["output_sha256"][name] == expected[name]
                            for name in ("footage.json", "ledger.jsonl",
                                         "review.md", "sequence.svg"))
            classification = child["classification"]
            classification_name = (classification.get("name")
                                   if isinstance(classification, dict)
                                   else classification)
            results[subject] = {
                "exit_status": exit_status,
                "export_id": child["export_id"],
                "export_id_match": child["export_id"] == expected["export_id"],
                "output_sha256": child["output_sha256"],
                "hashes_match": hashes_ok,
                "classification": classification,
                "classification_match": classification_name == EXPECTED_CLASSIFICATION[subject],
                "unqualified_mask": child["unqualified_mask"],
                "mask_match": child["unqualified_mask"] == EXPECTED_MASK[subject],
                "record_count": child["record_count"],
                "record_count_match": child["record_count"] == EXPECTED_RECORDS[subject],
                "historical_attestations_expected": EXPECTED_HISTORICAL[subject],
                "historical_pins_present": (
                    sum(1 for p in T.HIST if Path(p).exists()) == EXPECTED_HISTORICAL[subject]
                    if EXPECTED_HISTORICAL[subject] else True),
                "independent_check_count": recon["check_count"],
                "independent_passed": recon["passed"],
                "independent_failed": recon["failed"],
                "independent_ok": recon["check_count"] == 25
                                  and recon["passed"] == 25 and recon["failed"] == 0,
            }
    return {"subjects": results,
            "ok": all(r["export_id_match"] and r["hashes_match"]
                      and r["classification_match"] and r["mask_match"]
                      and r["record_count_match"] and r["independent_ok"]
                      and r["historical_pins_present"] and r["exit_status"] == 0
                      for r in results.values())}


def frozen_validator_fixture(baseline: str) -> dict:
    """New E2.5 integrated fixture: exercise the accepted frozen-validator C
    boundary with its source-pinned, independent drive-time expectation plan,
    under both normal and fail-fast ASan/UBSan configurations."""
    fixture_rel = "c/tests/validate_c30e_cctv_m5br2_fixture.c"
    fixture = REPO / fixture_rel
    fixture_sha = sha256_file(fixture)
    at_base = subprocess.run(["git", "-C", str(REPO), "show", "%s:%s" % (baseline, fixture_rel)],
                             capture_output=True, check=False)
    expectation_pinned = at_base.returncode == 0 and at_base.stdout == fixture.read_bytes()

    e17 = REPO / ("docs/experiments/evidence/C30E_E2_3C1_M5BR1/"
                  "run-20261217T180122Z/model-free-extraction-r5/extracted")
    sources = [str(fixture), "c/c30e_cctv_observer.c", "c/c30e_cctv_capture.c",
               "c/c30e_cctv_validator.c"]
    expected_line = ("VALIDATOR api=OK class=COMPLETE_FOR_PROFILE dims=63 "
                     "unqualified=0 implemented_valid=1 complete=1 findings=19")
    common = ["-std=c11", "-Wall", "-Wextra", "-Ic", "-DC30E_CCTV_ENABLED=1",
              "-DC30E_CCTV_CAPTURE_TEST", "-DC30E_CCTV_TEST_HOOKS"]
    configs = {
        "normal": (common, {}, "-O1"),
        "failfast_asan_ubsan": (
            common + ["-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-g"],
            {"ASAN_OPTIONS": "halt_on_error=1:abort_on_error=1:detect_leaks=0",
             "UBSAN_OPTIONS": "halt_on_error=1:print_stacktrace=1"},
            "-O1"),
    }
    results = {}
    with tempfile.TemporaryDirectory(prefix="e25-vfixture-") as td:
        tmp = Path(td)
        for name, (cflags, envadd, opt) in configs.items():
            binary = tmp / ("vfix-" + name)
            build = subprocess.run(["clang", *cflags, opt, *sources, "-lpthread",
                                    "-o", str(binary)], cwd=str(REPO),
                                   capture_output=True, text=True, check=False)
            entry = {"build_exit": build.returncode,
                     "build_stderr_tail": build.stderr.strip().splitlines()[-3:]}
            if build.returncode == 0:
                env = dict(os.environ)
                env.update(envadd)
                run = subprocess.run([str(binary), str(e17)], cwd=str(REPO),
                                     env=env, capture_output=True, text=True,
                                     timeout=60, check=False)
                first = (run.stdout.strip().splitlines() or [""])[0]
                entry.update({
                    "run_exit": run.returncode,
                    "validator_line": first,
                    "expected_validator_line": expected_line,
                    "validator_match": first == expected_line
                                       and run.returncode == 0
                                       and not run.stderr.strip(),
                })
            else:
                entry["validator_match"] = False
            results[name] = entry
    ok = expectation_pinned and all(v["validator_match"] for v in results.values())
    return {
        "fixture_source": fixture_rel,
        "fixture_source_sha256": fixture_sha,
        "expectation_plan_pinned_to_baseline": expectation_pinned,
        "expectation_provenance": "source-pinned drive-time constant in the accepted fixture; independent of footage",
        "subject": "17-event independent model-free fixture (retained)",
        "configurations": results,
        "ok": ok,
    }


# ---------------------------------------------------------------------------
def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--baseline", required=True)
    parser.add_argument("--evidence-dir", required=True)
    args = parser.parse_args(argv[1:])

    evidence = Path(args.evidence_dir).resolve()
    if evidence.exists():
        print("evidence directory already exists; refusing to modify it",
              file=sys.stderr)
        return 2

    # Verify the authorized baseline and committed implementation before creating
    # or writing any evidence.  Failure leaves the filesystem untouched.
    baseline = verify_baseline(args.baseline)
    if not baseline["all_match"]:
        print("baseline verification failed; no evidence written", file=sys.stderr)
        print(json.dumps(baseline, indent=2, sort_keys=True), file=sys.stderr)
        return 1
    evidence.mkdir(parents=True)
    write_json(evidence / "baseline.json", baseline)

    protected = verify_protected(args.baseline)
    write_json(evidence / "protected-paths.json", protected)

    write_json(evidence / "requirement-matrix.json", {
        "schema": "c30e.cctv.e25.requirement-matrix/1",
        "master": "Phase E2 + D1-D4",
        "tiers": [QUALIFIED_ACCEPTED, QUALIFIED_NEW, QUALIFIED_COMPONENT, PROFILE_LIMIT,
                  DEFERRED_RUNTIME, DEFERRED_ORCHESTRATION, BLOCKED],
        "requirements": REQUIREMENTS,
        "disposition": {t: sum(1 for r in REQUIREMENTS if r["tier"] == t)
                        for t in [QUALIFIED_ACCEPTED, QUALIFIED_NEW,
                                  QUALIFIED_COMPONENT, PROFILE_LIMIT, DEFERRED_RUNTIME, DEFERRED_ORCHESTRATION, BLOCKED]},
    })
    write_json(evidence / "evidence-reuse.json", {
        "schema": "c30e.cctv.e25.evidence-reuse/1",
        "reused": REUSE, "deferred_or_unavailable": DEFERRED,
    })

    controls = run_controls()
    write_json(evidence / "controls.json", controls)

    focused = run_focused_controls()
    write_json(evidence / "focused-controls.json", focused)

    r2_controls = run_e25r2_controls()
    write_json(evidence / "e25r2-controls.json", r2_controls)

    r2_compiled = run_e25r2_compiled_configs()
    write_json(evidence / "e25r2-compiled-configs.json", r2_compiled)

    recon = reconcile_subjects()
    write_json(evidence / "integration-reconciliation.json", recon)

    fixture = frozen_validator_fixture(args.baseline)
    write_json(evidence / "frozen-validator-fixture.json", fixture)

    checks = {
        "baseline_match": baseline["all_match"],
        "protected_paths_unchanged": protected["all_protected_identical"]
                                     and protected["scope_respected"],
        "controls_231_ok": controls["ok"],
        "focused_controls_ok": focused["ok"],
        "e25r2_controls_ok": r2_controls["ok"],
        "e25r2_compiled_configs_ok": r2_compiled["ok"],
        "integrated_reconciliation_ok": recon["ok"],
        "frozen_validator_fixture_ok": fixture["ok"],
    }
    write_json(evidence / "checks.json", checks)

    mandatory_blockers = [r["id"] for r in REQUIREMENTS if r["tier"] == BLOCKED]
    matrix_disposition = {t: sum(1 for r in REQUIREMENTS if r["tier"] == t)
                          for t in [QUALIFIED_ACCEPTED, QUALIFIED_NEW,
                                    QUALIFIED_COMPONENT, PROFILE_LIMIT,
                                    DEFERRED_RUNTIME, DEFERRED_ORCHESTRATION, BLOCKED]}

    manifest = {
        "schema": "c30e.cctv.e25.evidence-manifest/1",
        "campaign": "C30E E2.5 Integrated Deterministic Observer Qualification",
        "authorized_baseline": args.baseline,
        "tested_implementation_commit": baseline["local_head"],
        "control_count": controls["tests_run"],
        "matrix_disposition": matrix_disposition,
        "checks": checks,
        "campaign_execution_success": all(checks.values()),
        "mandatory_requirement_disposition": (
            "SATISFIED" if not mandatory_blockers else "BLOCKED"),
        "remaining_mandatory_blockers": mandatory_blockers,
        "authorized_scope_amendment": {
            "requirement_id": "A04",
            "disposition": DEFERRED_ORCHESTRATION,
            "decision_authority": "INDEPENDENT_ARCHITECTURAL_REVIEW_E2.6A",
            "qualification": False,
            "removal_or_waiver": False,
            "future_gate_discharge_required": True,
        },
        "technical_phase_qualified": False if mandatory_blockers else None,
        "note": "Final integrity and technical-phase verdict are in the excluded "
                "phase-verdict.json, bound to SHA256SUMS and the tested revision. "
                "Independent acceptance is not self-asserted.",
    }
    write_json(evidence / "evidence-manifest.json", manifest)

    # The finalized verdict is deliberately excluded from SHA256SUMS to avoid
    # circular hashing. Every other compact artifact is final before hashing.
    excluded = {"SHA256SUMS", "manifest-verification.txt", "phase-verdict.json"}
    lines = []
    for path in sorted(p for p in evidence.iterdir()
                       if p.is_file() and p.name not in excluded):
        lines.append("%s  %s" % (sha256_file(path), path.name))
    (evidence / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8")
    verify = subprocess.run(["shasum", "-a", "256", "-c", "SHA256SUMS"],
                            cwd=str(evidence), capture_output=True, text=True,
                            check=False)
    manifest_ok = verify.returncode == 0 and "FAILED" not in verify.stdout
    (evidence / "manifest-verification.txt").write_text(
        verify.stdout + verify.stderr
        + "\nevidence_integrity_ok=%s\n" % (str(manifest_ok).lower()),
        encoding="utf-8")

    future_orchestration_deferrals = [r["id"] for r in REQUIREMENTS
                                      if r["tier"] == DEFERRED_ORCHESTRATION]
    verdict = phase_verdict(checks, mandatory_blockers, manifest_ok,
                            future_orchestration_deferrals)
    verdict.update({
        "schema": "c30e.cctv.e25.phase-verdict/1",
        "requirement_matrix_disposition": matrix_disposition,
        "authorized_scope_amendment": {
            "requirement_id": "A04",
            "disposition": DEFERRED_ORCHESTRATION,
            "decision_authority": "INDEPENDENT_ARCHITECTURAL_REVIEW_E2.6A",
            "qualification": False,
            "removal_or_waiver": False,
            "future_gate_discharge_required": True,
        },
        "verified_manifest_sha256": sha256_file(evidence / "SHA256SUMS"),
        "tested_implementation_commit": baseline["local_head"],
        "review_scope": "campaign evidence and remaining blockers only; not self-acceptance",
    })
    write_json(evidence / "phase-verdict.json", verdict)

    print(json.dumps(checks, indent=2, sort_keys=True))
    print(json.dumps(verdict, indent=2, sort_keys=True))
    overall = verdict["campaign_execution_success"] and manifest_ok
    print("E2.5 CAMPAIGN", "PASS" if overall else "FAIL")
    return 0 if overall else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
