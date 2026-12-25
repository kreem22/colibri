#!/usr/bin/env python3
"""C31-02B-R1 qualification: exercise the ACTUAL real_spec().preflight()
implementation without stubbing the preflight callback and without launching a
model.

This verifies every preflight dependency and condition the live launch will
enforce: protected revisions, baseline ancestry, branch, clean tracked
worktree, free port 8001, absent gateway pid/stop files, pinned observer /
client / workload / GGUF identities, the accepted canonical Arm A manifest
identity, model-file identities, and the prompt-cache snapshot.

Requires a clean committed worktree (the preflight itself enforces that), so
run it after committing the correction. Reads the 11 GB GGUF once (~20-30s).
No model is launched and no campaign state is touched.
"""
import subprocess
import unittest

import campaign_runner as r


class RealPreflightTests(unittest.TestCase):
    def test_canonical_observer_only_configuration(self):
        spec = r.real_spec()
        # Canonical observer-only launch configuration is present in the env.
        self.assertEqual(spec["env"]["COLI_C31_DRY"], "0")
        self.assertEqual(spec["env"]["COLI_C31_OPPORTUNITY_OBS"], "1")
        self.assertEqual(spec["env"]["COLI_C31_DIAG"], "1")
        # The observer executable is pinned, not the historical R2B engine.
        self.assertEqual(spec["env"]["COLI_ENGINE"], str(r.OBSERVER))

    def test_real_preflight_passes_and_pins_identities(self):
        spec = r.real_spec()
        # Exercise the actual preflight callback (not stubbed). It performs all
        # real dependency checks and returns the launch identity record.
        identity = spec["preflight"]()
        # Pinned identities are recorded and match the pins.
        self.assertEqual(identity["observer_sha256"], r.OBSERVER_SHA256)
        self.assertEqual(identity["client_sha256"], r.CLIENT_HASH)
        self.assertEqual(identity["workload_sha256"], r.WORKLOAD_HASH)
        self.assertEqual(identity["gguf_sha256"], r.GGUF_HASH)
        self.assertEqual(identity["accepted_arm_a_sha256"], r.ACCEPTED_ARM_A_SHA256)
        # Observer-only configuration is recorded (COLI_C31_DRY is excluded from
        # the record by the R2B-derived pattern but is set in the env above).
        self.assertEqual(identity["configuration"]["COLI_C31_OPPORTUNITY_OBS"], "1")
        # HEAD is recorded and matches the current worktree HEAD.
        head = subprocess.check_output(
            ["git", "-C", str(r.ROOT), "rev-parse", "HEAD"], text=True).strip()
        self.assertEqual(identity["head"], head)
        # Model-file and prompt-cache identities are recorded.
        self.assertIsInstance(identity["model_files"], dict)
        self.assertGreater(len(identity["model_files"]), 0)
        self.assertIsInstance(identity["cache_files"], dict)
        # Runner and gateway-entry identities are recorded.
        self.assertEqual(len(identity["runner_sha256"]), 64)
        self.assertEqual(len(identity["gateway_entry_sha256"]), 64)

    def test_preflight_rejects_tampered_observer_identity(self):
        # The identity check genuinely enforces the observer pin (negative
        # control): a non-matching observer executable is refused.
        import tempfile
        from pathlib import Path
        with tempfile.NamedTemporaryFile() as f:
            f.write(b"not the pinned observer binary")
            f.flush()
            with self.assertRaises(r.Refusal):
                r.check_identities(observer=Path(f.name))


if __name__ == "__main__":
    unittest.main(verbosity=2)