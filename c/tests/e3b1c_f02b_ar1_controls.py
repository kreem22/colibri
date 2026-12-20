#!/usr/bin/env python3
"""E3B1C-F02B-AR1 deterministic qualification controls.

Eight NEW isolated controls (A–H). No historical control names are reused.
These controls exercise the minimal qualification gateway and the
independent safety guard. No real process operations are performed.

Run only from the committed implementation tree. Do not import or execute
the unpublished previous gateway module.
"""

from __future__ import annotations

import secrets
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO_ROOT = HERE.parent.parent
sys.path.insert(0, str(REPO_ROOT))
sys.path.insert(0, str(HERE))

from deterministic_gateway import (
    ControlledCreationPath,
    IdentityHandle,
    CreationReceipt,
    IdentityRegistry,
    IdentityState,
    RecordingBackend,
    QualificationGateway,
)
import e3b1c_f02b_ar1_safety_guard as guard

RESULTS: dict[str, dict] = {}


def _setup():
    """Create fresh creation path, registry, backend and gateway."""
    path = ControlledCreationPath()
    registry = IdentityRegistry(path)
    backend = RecordingBackend()
    gateway = QualificationGateway(registry, backend)
    return path, registry, backend, gateway


def control_a_unknown_identity():
    """A. Unknown identity refused by default."""
    guard.install_guard()
    try:
        path, registry, backend, gateway = _setup()
        # Create a random identity handle not registered.
        fake_identity = IdentityHandle(secrets.token_hex(16), generation=999)
        result = gateway.signal(fake_identity, 15)  # SIGTERM
        assert result["accepted"] is False, result
        assert backend.attempts[-1]["allowed"] is False, backend.attempts[-1]
        return {"passed": True, "detail": "unknown identity refused"}
    finally:
        guard.remove_guard()


def control_b_fabricated_receipt():
    """B. Fabricated creation receipt rejected."""
    guard.install_guard()
    try:
        path, registry, backend, gateway = _setup()
        # Create a fabricated receipt (random token, not in issuance log).
        fake_receipt = CreationReceipt(
            token=secrets.token_hex(16),
            identity_token=secrets.token_hex(16),
            sequence=1,
        )
        # Attempt to register with fabricated receipt should fail.
        fake_identity = IdentityHandle(secrets.token_hex(16), generation=1)
        try:
            registry.register(fake_identity, fake_receipt)
            # If registration succeeded unexpectedly, fail the control.
            raise AssertionError("fabricated receipt was accepted")
        except ValueError:
            pass  # expected
        # Also attempt to signal with unregistered identity.
        result = gateway.signal(fake_identity, 15)
        assert result["accepted"] is False, result
        return {"passed": True, "detail": "fabricated receipt rejected"}
    finally:
        guard.remove_guard()


def control_c_discovery_only_identity():
    """C. Discovery-only identity refused."""
    guard.install_guard()
    try:
        path, registry, backend, gateway = _setup()
        # Simulate a discovered identity not registered.
        discovered_identity = IdentityHandle(secrets.token_hex(16), generation=42)
        result = gateway.signal(discovered_identity, 15)
        assert result["accepted"] is False, result
        return {"passed": True, "detail": "discovery-only identity refused"}
    finally:
        guard.remove_guard()


def control_d_stale_or_replaced_identity():
    """D. Stale or replaced identity refused."""
    guard.install_guard()
    try:
        path, registry, backend, gateway = _setup()
        identity, receipt = path.create_simulated_process("test")
        registry.register(identity, receipt)
        # Mark identity as stale (simulating replacement).
        registry.mark_stale(identity.token)
        result = gateway.signal(identity, 15)
        assert result["accepted"] is False, result
        return {"passed": True, "detail": "stale identity refused"}
    finally:
        guard.remove_guard()


def control_e_ambiguous_ownership():
    """E. Ambiguous ownership or observation loss refused."""
    guard.install_guard()
    try:
        path, registry, backend, gateway = _setup()
        identity, receipt = path.create_simulated_process("test")
        registry.register(identity, receipt)
        # Mark identity as ambiguous (simulating observation loss).
        registry.mark_ambiguous(identity.token)
        result = gateway.signal(identity, 15)
        assert result["accepted"] is False, result
        return {"passed": True, "detail": "ambiguous identity refused"}
    finally:
        guard.remove_guard()


def control_f_valid_simulated_ownership():
    """F. Valid simulated ownership reaching the recording backend only."""
    guard.install_guard()
    try:
        path, registry, backend, gateway = _setup()
        identity, receipt = path.create_simulated_process("test")
        registry.register(identity, receipt)
        result = gateway.signal(identity, 15)
        assert result["accepted"] is True, result
        assert backend.attempts[-1]["allowed"] is True, backend.attempts[-1]
        # Ensure no native operation was performed (guard would have raised).
        return {"passed": True, "detail": "valid ownership reached recording backend"}
    finally:
        guard.remove_guard()


def control_g_backend_denial_or_failure():
    """G. Backend denial or failure."""
    guard.install_guard()
    try:
        path, registry, backend, gateway = _setup()
        # Use a backend that denies all operations.
        deny_backend = RecordingBackend(deny_all=True)
        deny_gateway = QualificationGateway(registry, deny_backend)
        identity, receipt = path.create_simulated_process("test")
        registry.register(identity, receipt)
        result = deny_gateway.signal(identity, 15)
        assert result["accepted"] is False, result
        return {"passed": True, "detail": "backend denial recorded"}
    finally:
        guard.remove_guard()


def control_h_attempted_gateway_bypass():
    """H. Attempted gateway bypass rejected by the independent test guard.

    This control genuinely exercises the independent guard enforcement
    without delivering an actual OS signal. It attempts to call a
    forbidden process-creation primitive (subprocess.Popen) and expects
    the guard to raise ForbiddenOperationError.
    """
    guard.install_guard()
    try:
        # Attempt to bypass the gateway by calling a forbidden primitive.
        # The guard must raise before any real operation occurs.
        import subprocess

        try:
            subprocess.Popen(["echo", "bypass"])
            # If we reach here, the guard failed to intercept.
            raise AssertionError("guard did not intercept subprocess.Popen")
        except guard.ForbiddenOperationError:
            pass  # expected
        # Also attempt os.kill (guard should raise).
        import os

        try:
            os.kill(1, 9)
            raise AssertionError("guard did not intercept os.kill")
        except guard.ForbiddenOperationError:
            pass  # expected
        return {"passed": True, "detail": "gateway bypass rejected by guard"}
    finally:
        guard.remove_guard()


CONTROLS = [
    ("control_a_unknown_identity", control_a_unknown_identity),
    ("control_b_fabricated_receipt", control_b_fabricated_receipt),
    ("control_c_discovery_only_identity", control_c_discovery_only_identity),
    ("control_d_stale_or_replaced_identity", control_d_stale_or_replaced_identity),
    ("control_e_ambiguous_ownership", control_e_ambiguous_ownership),
    ("control_f_valid_simulated_ownership", control_f_valid_simulated_ownership),
    ("control_g_backend_denial_or_failure", control_g_backend_denial_or_failure),
    ("control_h_attempted_gateway_bypass", control_h_attempted_gateway_bypass),
]


if __name__ == "__main__":
    import json

    for name, fn in CONTROLS:
        try:
            RESULTS[name] = {"passed": True, "detail": fn()}
        except Exception as exc:
            RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}"}
    verdict = {
        "schema": "c30e.e3b1c-f02b-ar1.deterministic-qualification-controls/1",
        "controls": RESULTS,
        "count": len(RESULTS),
        "passed": sum(r["passed"] for r in RESULTS.values()),
        "ok": bool(RESULTS) and all(r["passed"] for r in RESULTS.values()),
        "scope": "deterministic qualification controls only; production lifecycle NOT qualified",
        "actual_colibri_model_launches": 0,
        "real_process_operations": False,
    }
    print(json.dumps(verdict, indent=2, sort_keys=True))
    raise SystemExit(0 if verdict["ok"] else 1)
