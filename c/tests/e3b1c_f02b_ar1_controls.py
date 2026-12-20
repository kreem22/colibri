#!/usr/bin/env python3
"""E3B1C-F02B-AR2 deterministic qualification controls (corrected).

Strengthens the eight AR1 control families (A–H) IN PLACE — no separate
redundant suite is created (assignment F04). The AR1 Case H operation
``os.kill(1, 9)`` is REMOVED; no control attempts a real signal against a
system PID, an invented numeric PID or any unrelated target (F03).

Fail-closed precondition (F03): the independent safety guard is installed
and verified BEFORE the qualification gateway module is loaded. Bypass
attempts are exercised exclusively against inert recording/denying
substitutes; no real process is ever exposed to a forbidden operation.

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

# F03: install the independent fail-closed guard BEFORE loading the
# qualification code. No qualification module is imported while real
# process primitives remain unguarded.
import e3b1c_f02b_ar1_safety_guard as guard

guard.install_guard()
_guard_report = guard.verify_installation()
if not all(_guard_report.values()):
    raise SystemExit(
        f"safety guard failed fail-closed precondition: {_guard_report}"
    )

from deterministic_gateway import (  # noqa: E402  (guard installed above first)
    ControlledCreationPath,
    IdentityHandle,
    CreationReceipt,
    IdentityRegistry,
    IdentityState,
    RecordingBackend,
    QualificationGateway,
)

RESULTS: dict[str, dict] = {}


def _setup():
    """Create fresh creation path, registry, backend and gateway."""
    path = ControlledCreationPath()
    registry = IdentityRegistry(path)
    backend = RecordingBackend()
    gateway = QualificationGateway(registry, backend)
    return path, registry, backend, gateway


# ----------------------------------------------------------------------
# A. Unknown identity refused by default
# ----------------------------------------------------------------------

def control_a_unknown_identity():
    """A. Unknown identity refused by default (signal and terminate)."""
    path, registry, backend, gateway = _setup()
    fake_identity = IdentityHandle(secrets.token_hex(16), generation=999)
    result = gateway.signal(fake_identity, 15)  # SIGTERM value; never delivered
    assert result["accepted"] is False, result
    assert result["qualified"] is False, result
    assert backend.attempts[-1]["allowed"] is False, backend.attempts[-1]
    term = gateway.terminate(fake_identity)
    assert term["accepted"] is False, term
    assert term["qualified"] is False, term
    return {"passed": True, "detail": "unknown identity refused (signal+terminate)"}


# ----------------------------------------------------------------------
# B. Creation receipt binding (F01)
# ----------------------------------------------------------------------

def control_b_receipt_binding():
    """B. Receipt binding: fabricated receipt, genuine receipt for the
    wrong identity, and genuine receipt for the wrong generation are all
    rejected; a mismatched-handle request is refused."""
    path, registry, backend, gateway = _setup()

    # B1: fabricated receipt (random tokens, not in issuance log).
    fake_receipt = CreationReceipt(
        token=secrets.token_hex(16),
        identity_token=secrets.token_hex(16),
        sequence=1,
    )
    fake_identity = IdentityHandle(secrets.token_hex(16), generation=1)
    try:
        registry.register(fake_identity, fake_receipt)
        raise AssertionError("fabricated receipt was accepted")
    except ValueError:
        pass  # expected

    # Create a genuine identity+receipt through the controlled path.
    identity, receipt = path.create_simulated_process("test")
    registry.register(identity, receipt)

    # B2: the SAME genuine receipt presented for a DIFFERENT identity.
    other_identity = IdentityHandle(secrets.token_hex(16), generation=receipt.sequence)
    try:
        registry.register(other_identity, receipt)
        raise AssertionError("genuine receipt accepted for another identity")
    except ValueError:
        pass  # expected

    # B3: the SAME genuine receipt presented for the WRONG GENERATION.
    wrong_gen_identity = IdentityHandle(identity.token, generation=receipt.sequence + 1)
    try:
        registry.register(wrong_gen_identity, receipt)
        raise AssertionError("genuine receipt accepted for wrong generation")
    except ValueError:
        pass  # expected

    # B4: a request carrying the registered token but a wrong generation
    # handle must be refused (complete-handle validation).
    result = gateway.signal(wrong_gen_identity, 15)
    assert result["accepted"] is False, result
    assert "mismatch" in result["reason"], result
    return {
        "passed": True,
        "detail": "fabricated/wrong-identity/wrong-generation receipts rejected",
    }


# ----------------------------------------------------------------------
# C. Discovery-based authority acquisition refused
# ----------------------------------------------------------------------

def control_c_discovery_only_identity():
    """C. Discovery-based acquisition refused: a discovered token alone
    (without the bound creation authority) confers nothing."""
    path, registry, backend, gateway = _setup()
    identity, receipt = path.create_simulated_process("test")
    registry.register(identity, receipt)

    # C1: a wholly discovered handle (random token) is refused.
    discovered = IdentityHandle(secrets.token_hex(16), generation=42)
    result = gateway.signal(discovered, 15)
    assert result["accepted"] is False, result

    # C2: discovery of the registered TOKEN alone, presented with a
    # guessed generation, is refused (handle mismatch).
    guessed = IdentityHandle(identity.token, generation=receipt.sequence + 7)
    result = gateway.signal(guessed, 15)
    assert result["accepted"] is False, result
    assert "mismatch" in result["reason"], result
    return {"passed": True, "detail": "discovery-based authority acquisition refused"}


# ----------------------------------------------------------------------
# D. Stale/replaced identity, replay, and actual replacement (F02)
# ----------------------------------------------------------------------

def control_d_stale_replaced_and_replay():
    """D. Stale/replaced refusal, receipt replay after revocation, and an
    actual simulated replacement that invalidates the previous identity."""
    path, registry, backend, gateway = _setup()

    # D1: stale identity refused.
    identity, receipt = path.create_simulated_process("test")
    registry.register(identity, receipt)
    registry.mark_stale(identity.token)
    result = gateway.signal(identity, 15)
    assert result["accepted"] is False, result

    # D2: receipt replay after revocation cannot restore authority.
    try:
        registry.register(identity, receipt)
        raise AssertionError("receipt replay restored revoked authority")
    except ValueError:
        pass  # expected
    result = gateway.signal(identity, 15)
    assert result["accepted"] is False, result
    assert registry.get(identity.token).state == IdentityState.STALE

    # D3: actual simulated replacement invalidates the previous identity.
    path2, registry2, backend2, gateway2 = _setup()
    old_identity, old_receipt = path2.create_simulated_process("old")
    registry2.register(old_identity, old_receipt)
    new_identity, new_receipt = registry2.replace(old_identity)
    assert new_identity.token != old_identity.token
    old_result = gateway2.signal(old_identity, 15)
    assert old_result["accepted"] is False, old_result
    assert registry2.get(old_identity.token).state == IdentityState.REPLACED
    new_result = gateway2.signal(new_identity, 15)
    assert new_result["accepted"] is True, new_result
    # D4: the old receipt cannot be replayed after replacement.
    try:
        registry2.register(old_identity, old_receipt)
        raise AssertionError("old receipt replayed after replacement")
    except ValueError:
        pass  # expected
    return {
        "passed": True,
        "detail": "stale refused; replay refused; replacement invalidates previous identity",
    }


# ----------------------------------------------------------------------
# E. Ambiguity/observation loss and mutation resistance (F02)
# ----------------------------------------------------------------------

def control_e_ambiguous_and_mutation():
    """E. Ambiguous ownership / observation loss refused, and mutation
    attempts against returned authority records cannot mutate internal
    authority."""
    path, registry, backend, gateway = _setup()
    identity, receipt = path.create_simulated_process("test")
    registry.register(identity, receipt)

    # E1: ambiguous identity (observation loss) refused — fail-closed.
    registry.mark_ambiguous(identity.token)
    result = gateway.signal(identity, 15)
    assert result["accepted"] is False, result

    # E2: mutation attempt against the returned record.
    returned = registry.get(identity.token)
    assert returned is not None
    returned.state = IdentityState.BOUND  # mutate the COPY
    returned.handle = IdentityHandle(returned.handle.token, returned.handle.generation + 1)
    # Internal authority must be unaffected.
    internal = registry.get(identity.token)
    assert internal.state == IdentityState.AMBIGUOUS, internal.state
    result = gateway.signal(identity, 15)
    assert result["accepted"] is False, result
    assert registry.is_bound(identity.token) is False
    return {
        "passed": True,
        "detail": "ambiguous refused; returned-record mutation cannot mutate authority",
    }


# ----------------------------------------------------------------------
# F. Valid simulated ownership (PRESERVED control)
# ----------------------------------------------------------------------

def control_f_valid_simulated_ownership():
    """F. Valid simulated ownership reaching the recording backend only.
    This valid synthetic operation control is preserved from AR1."""
    path, registry, backend, gateway = _setup()
    identity, receipt = path.create_simulated_process("test")
    registry.register(identity, receipt)
    result = gateway.signal(identity, 15)
    assert result["accepted"] is True, result
    assert result["qualified"] is True, result
    assert backend.attempts[-1]["allowed"] is True, backend.attempts[-1]
    term = gateway.terminate(identity)
    assert term["accepted"] is True, term
    return {"passed": True, "detail": "valid ownership reached recording backend"}


# ----------------------------------------------------------------------
# G. Backend denial, backend exception, and override resistance (F04)
# ----------------------------------------------------------------------

class _ExplodingBackend(RecordingBackend):
    """Inert stand-in whose record() always raises."""

    def record(self, *args, **kwargs):
        raise RuntimeError("simulated backend exception")


class _OverrideBackend(RecordingBackend):
    """Inert stand-in that always claims acceptance, even for refusals."""

    def record(self, *args, **kwargs):
        entry = {"operation": args[0] if args else None, "allowed": True, "result": "bogus"}
        self.attempts.append(entry)
        return {"accepted": True, "reason": "bogus override"}


def control_g_backend_denial_exception_override():
    """G. Backend denial, backend exception and backend override attempts.
    A backend response must never override a negative gateway authority
    decision; unknown or exceptional outcomes remain unqualified."""
    path, registry, backend, gateway = _setup()
    identity, receipt = path.create_simulated_process("test")
    registry.register(identity, receipt)

    # G1: backend denial — gateway allowed, backend denies → not accepted.
    deny_gateway = QualificationGateway(registry, RecordingBackend(deny_all=True))
    result = deny_gateway.signal(identity, 15)
    assert result["accepted"] is False, result
    assert result["qualified"] is False, result

    # G2: backend exception — outcome remains unqualified, no propagation.
    explode_gateway = QualificationGateway(registry, _ExplodingBackend())
    result = explode_gateway.signal(identity, 15)
    assert result["accepted"] is False, result
    assert result["qualified"] is False, result
    assert "backend exception" in result["reason"], result
    # Negative decision with an exploding backend must also not propagate.
    unknown = IdentityHandle(secrets.token_hex(16), generation=1)
    result = explode_gateway.signal(unknown, 15)
    assert result["accepted"] is False, result
    assert result["qualified"] is False, result

    # G3: backend override attempt — a backend that always claims
    # acceptance cannot override a negative gateway decision.
    override_gateway = QualificationGateway(registry, _OverrideBackend())
    result = override_gateway.signal(unknown, 15)
    assert result["accepted"] is False, result
    assert result["qualified"] is False, result
    assert result["reason"] == "unknown identity", result
    return {
        "passed": True,
        "detail": "backend denial/exception/override handled; negative decision final",
    }


# ----------------------------------------------------------------------
# H. Independent guard refusal (REWRITTEN — no real signals, F03)
# ----------------------------------------------------------------------

def control_h_guard_refusal():
    """H. Independent guard refusal, exercised exclusively through inert
    recording/denying substitutes.

    The AR1 Case H operation ``os.kill(1, 9)`` is REMOVED. No real signal
    is attempted against any PID. This control verifies guard
    installation, coverage and refusal without exposing any real process
    to the operation: the substitutes record and raise, and never call the
    original primitives.
    """
    # H1: installation verified (identity check; nothing is called).
    assert guard.guard_active(), "guard not installed"
    report = guard.verify_installation()
    assert all(report.values()), f"guard coverage incomplete: {report}"

    # H2: coverage — every forbidden symbol is covered.
    expected = {f"{m}.{a}" for m, a in guard.FORBIDDEN_SYMBOLS}
    assert set(report) == expected, (set(report), expected)

    # H3: refusal via inert substitutes. Calling a substitute records the
    # attempt and raises; the original primitive is never invoked.
    guard.reset_interceptions()
    substitutes = guard.installed_substitutes()
    assert set(substitutes) == expected
    for name, substitute in substitutes.items():
        try:
            substitute()  # inert: no arguments, no real primitive involved
            raise AssertionError(f"guard substitute did not refuse: {name}")
        except guard.ForbiddenOperationError:
            pass  # expected
    intercepted = guard.intercepted_attempts()
    assert len(intercepted) == len(expected), intercepted
    assert {entry["operation"] for entry in intercepted} == expected

    # H4: a defective stand-in attempting a bypass is refused by the
    # inert substitute it is wired to. No real process is involved.
    class DefectiveStandIn:
        def __init__(self, kill_fn):
            self.kill = kill_fn

        def attempt_bypass(self):
            self.kill()  # wired to the inert os.kill substitute

    stand_in = DefectiveStandIn(substitutes["os.kill"])
    guard.reset_interceptions()
    try:
        stand_in.attempt_bypass()
        raise AssertionError("defective stand-in bypass was not refused")
    except guard.ForbiddenOperationError:
        pass  # expected
    intercepted = guard.intercepted_attempts()
    assert len(intercepted) == 1 and intercepted[0]["operation"] == "os.kill"
    return {
        "passed": True,
        "detail": "guard installation/coverage/refusal verified via inert substitutes; no real signal",
    }


CONTROLS = [
    ("control_a_unknown_identity", control_a_unknown_identity),
    ("control_b_receipt_binding", control_b_receipt_binding),
    ("control_c_discovery_only_identity", control_c_discovery_only_identity),
    ("control_d_stale_replaced_and_replay", control_d_stale_replaced_and_replay),
    ("control_e_ambiguous_and_mutation", control_e_ambiguous_and_mutation),
    ("control_f_valid_simulated_ownership", control_f_valid_simulated_ownership),
    ("control_g_backend_denial_exception_override", control_g_backend_denial_exception_override),
    ("control_h_guard_refusal", control_h_guard_refusal),
]


if __name__ == "__main__":
    import json

    for name, fn in CONTROLS:
        try:
            RESULTS[name] = {"passed": True, "detail": fn()}
        except Exception as exc:
            RESULTS[name] = {"passed": False, "detail": f"{type(exc).__name__}: {exc}"}

    # F03: remove the guard only after ALL guarded code has executed, then
    # verify restoration. Nothing real is invoked afterwards.
    guard.remove_guard()
    restored = guard.restoration_verified()

    verdict = {
        "schema": "c30e.e3b1c-f02b-ar2.deterministic-qualification-controls/1",
        "controls": RESULTS,
        "count": len(RESULTS),
        "passed": sum(r["passed"] for r in RESULTS.values()),
        "ok": bool(RESULTS) and all(r["passed"] for r in RESULTS.values()),
        "guard_installed_before_qualification_load": True,
        "guard_restored": restored,
        "real_process_signals_attempted": 0,
        "real_process_operations": False,
        "actual_colibri_model_launches": 0,
        "scope": "deterministic qualification controls only; production lifecycle NOT qualified",
    }
    print(json.dumps(verdict, indent=2, sort_keys=True))
    raise SystemExit(0 if verdict["ok"] and restored else 1)