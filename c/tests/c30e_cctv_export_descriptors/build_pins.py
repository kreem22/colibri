#!/usr/bin/env python3
"""Regenerate the reviewed E2.4B descriptor/attestation pins.

Offline, stdlib-only, no evidence modification. Run from any directory. The
output digests are integrity pins, not authentication.
"""
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
E1 = "docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z/on-metal"
F17 = "docs/experiments/evidence/C30E_E2_3C1_M5BR1/run-20261217T180122Z/model-free-extraction-r5/extracted"
F01 = "docs/experiments/evidence/C30E_E2_3C1_M5BR2/run-20261217T215734Z/f01"


def canonical(obj):
    return (json.dumps(obj, sort_keys=True, separators=(",", ":"),
                       ensure_ascii=True, allow_nan=False) + "\n").encode("utf-8")


def digest(data):
    return hashlib.sha256(data).hexdigest()


SUBJECTS = {
    "m5br1-889-on-metal": {
        "events": ("34905ef249996d6dc4f1a2bb51782781e819ae6320c2a0225059ce334e45856f", 455168),
        "manifest": ("d98abf19308f00a249618bab9bec88cda864b5864b9d9a5a366e7020b4266300", 120),
        "stats": ("268327e5fdfae8f1912a6ee3105038be5fc0f57661557047445b9aae9841bc0f", 160),
        "scope": ("01367350b6b6b8a75c6199dcd23c16ac8d186f6c4afb9c519b431ec74c6d5249", 36),
        "metadata": ("11a527b4a3e2cacf21888313e4b9da1c97c7ef7508225cf6f7a073a044040a77", 961),
    },
    "m5a-17-fixture": {
        "events": ("6c71324895c83c0447f3d3b6bc7baa45686bd0c21d8f787dd5a32f6e15fba51e", 8704),
        "manifest": ("958087cfa9c3325de46702e24423531d0424b74efac4880ff0bdc4b4f75443c0", 120),
        "stats": ("1323882e7cdcf8a2258b08ff11f3f76146ced8ffe5d620e4e8f7cad8333a5d30", 160),
        "scope": ("cc22b120de915c55e60f7690feff77ad9832563733451ede6194f6bc993f092d", 36),
    },
}

SOURCES = {
    "positive.log": (26445, "ea2598cb35719c163bfc7f814d1fb20a51d868b64961a742a6122ffdcfd80754"),
    "model-free-fixture.log": (1732, "7ed415adac9d487e779a7c52182728c2e14329966945d19b0b406da971462117"),
    "validator-r1.log": (169834, "bb41a2af725e5fc7ae3d93637ce1be08fd14b720603c30806b2b2d4993b23889"),
    "validator-r2.log": (170440, "1a906f2a0b2f2cf45a2f8de312e768ad8208e42f233330e104acdb903cb271e4"),
    "validator-r3.log": (61837, "b40e1f16b0ec390faa3a82eb718b504301b054162c062bb9cde9745a40042693"),
    "validator-r4.log": (61505, "2e89d3ec8f7b474b167ad1372b52e85ad2dc8820df86a17ea13f9b1081ba29a4"),
    "validator-r5.log": (27519, "12ebd89fd499dccc789607ac848bbb139549f04f03f3a32658aa1ef952626def"),
    "validator-r6.log": (26075, "8fdb78007b0d1ae6951e2f9f316dffb9dd3818a03dc248a5e332bcd43b811bf8"),
}

HISTORICAL = [
    ("r1", "INVALID", 0, 63, 2048),
    ("r2", "INVALID", 0, 63, 2048),
    ("r3", "INVALID", 0, 9, 815),
    ("r4", "INDETERMINATE", 3, 1, 811),
    ("r5", "INDETERMINATE", 3, 1, 349),
    ("r6", "COMPLETE_FOR_PROFILE", 2, 0, 329),
]


def attestation(att_id, subject, role, source, classification, code, dims, unqualified, written, valid, complete):
    length, sha = SOURCES[source]
    return {
        "schema": "c30e.cctv.validator-attestation/1",
        "attestation_id": att_id,
        "subject_id": subject,
        "role": role,
        "validator_contracts": {"contract_version": 7, "profile_version": 6, "provenance_version": 6},
        "source_artifact": {"logical_name": source, "byte_length": length, "sha256": sha},
        "subject_digests": {k: v[0] for k, v in SUBJECTS[subject].items()},
        "result": {
            "api_status": "OK",
            "classification": classification,
            "classification_code": code,
            "dimensions_evaluated": dims,
            "dimensions_interrupted": 0,
            "unqualified_dimensions": unqualified,
            "implemented_dimensions_valid": valid,
            "completeness_established": complete,
            "analysis_eligibility": "UNKNOWN",
            "findings_written": written,
            "findings_total": None,
            "findings_truncated": None,
        },
        "provenance_assertions": {
            "expectations_independent": complete,
            "relationship_expectations_independent": complete,
            "task_existence_independent": complete,
        },
        "limitations": ["caller_supplied_unauthenticated", "findings_total_unavailable", "findings_truncated_unavailable"],
    }


def write_json(name, obj):
    data = canonical(obj)
    (HERE / name).write_bytes(data)
    return digest(data)


def main():
    descriptor_bytes = (HERE / "c30e-cctv-v1-arm64-darwin-logical.json").read_bytes()
    descriptor_sha = digest(descriptor_bytes)
    (HERE / "c30e-cctv-v1-arm64-darwin-logical.json.sha256").write_text(
        descriptor_sha + "  c30e-cctv-v1-arm64-darwin-logical.json\n", encoding="utf-8")

    canonical_889 = write_json("attest-m5br1-889-canonical.json", attestation(
        "m5br2-f01-positive-canonical-v1", "m5br1-889-on-metal", "canonical", "positive.log",
        "INDETERMINATE", 0, 63, 9, 332, False, False))
    canonical_17 = write_json("attest-m5a-17-canonical.json", attestation(
        "m5br2-f01-fixture-canonical-v1", "m5a-17-fixture", "canonical", "model-free-fixture.log",
        "COMPLETE_FOR_PROFILE", 2, 63, 0, 19, True, True))
    historical = []
    for tag, cls, code, unc, written in HISTORICAL:
        name = "attest-m5br1-%s-historical.json" % tag
        historical.append({
            "attestation_id": "m5br1-%s-historical-v1" % tag,
            "file": name,
            "sha256": write_json(name, attestation(
                "m5br1-%s-historical-v1" % tag, "m5br1-889-on-metal", "historical",
                "validator-%s.log" % tag, cls, code, 63, unc, written,
                cls == "COMPLETE_FOR_PROFILE", cls == "COMPLETE_FOR_PROFILE")),
        })

    context = write_json("scope-context-889.json", {
        "schema": "c30e.cctv.scope-context/1",
        "context_id": "e1-3902-scope-context-v1",
        "subject_id": "m5br1-889-on-metal",
        "whole_request_gpu_commands": 3902,
        "prefill_gpu_commands": 3278,
        "decode_gpu_commands": 624,
        "camera_admitted_gpu_commands": 32,
        "source_artifact": {"logical_name": "accepted E1 accounting (M5BR1/M5BR2 records)",
                            "byte_length": None, "sha256": None},
        "assertion": "external_caller_assertion_not_camera_derived",
        "limitations": ["complete_camera_coverage_not_established"],
    })

    bindings = {
        "schema": "c30e.cctv.export-bindings/1",
        "bindings_id": "e2.4b-retained-subjects-v1",
        "descriptor": {
            "file": "c30e-cctv-v1-arm64-darwin-logical.json",
            "sha256": descriptor_sha,
            "descriptor_id": "arm64-darwin-c30e-cctv-v1-logical/1",
            "abi": "arm64-darwin",
            "endianness": "little",
            "schema_version": 1,
        },
        "subjects": {
            "m5br1-889-on-metal": {
                "profile": "c30e.cctv.camera-profile/965-v1",
                "subject_digests": {k: v[0] for k, v in SUBJECTS["m5br1-889-on-metal"].items()},
                "expected_counts": {
                    "events": 889, "task_records": 729, "gpu_records": 160,
                    "distinct_task_family_ids": 243, "distinct_gpu_command_task_ids": 32,
                    "distinct_union_task_ids": 275, "task_records_with_parent": 726,
                    "gpu_commands": 32, "gemv_commands": 29, "multi_commands": 3,
                },
                "canonical": {"attestation_id": "m5br2-f01-positive-canonical-v1", "sha256": canonical_889, "role": "canonical"},
                "historical": historical,
                "contexts": [{"context_id": "e1-3902-scope-context-v1", "sha256": context}],
            },
            "m5a-17-fixture": {
                "profile": "c30e.cctv.camera-profile/965-v1",
                "subject_digests": {k: v[0] for k, v in SUBJECTS["m5a-17-fixture"].items()},
                "expected_counts": {
                    "events": 17, "task_records": 12, "gpu_records": 5,
                    "distinct_task_family_ids": 4, "distinct_gpu_command_task_ids": 1,
                    "distinct_union_task_ids": 5, "task_records_with_parent": 9,
                    "gpu_commands": 1, "gemv_commands": 1, "multi_commands": 0,
                },
                "canonical": {"attestation_id": "m5br2-f01-fixture-canonical-v1", "sha256": canonical_17, "role": "canonical"},
                "historical": [],
                "contexts": [],
            },
        },
    }
    bindings_sha = write_json("bindings.json", bindings)
    (HERE / "bindings.json.sha256").write_text(
        bindings_sha + "  bindings.json\n", encoding="utf-8")
    print("descriptor_sha256=" + descriptor_sha)
    print("bindings_sha256=" + bindings_sha)


if __name__ == "__main__":
    main()
