#!/usr/bin/env python3
"""E3B1C-F02B-AR2 independent deterministic safety guard.

This guard is a TEST-SAFETY ENFORCEMENT mechanism, not a general security
sandbox. It replaces forbidden process-creation and signalling primitives
with inert recording/denying substitutes so that any accidental call during
deterministic qualification controls raises immediately, preventing real
process operations.

Honest limitations (do not overstate):
- Python monkey-patching of module attributes is NOT a general security
  sandbox. It does not prevent code that captures the original callable
  before installation, reaches into C internals, or uses unpatched entry
  points. The guarantee is limited to rejecting the specific forbidden
  operations listed below WHEN the guard is installed and verified before
  the guarded code runs.
- The guard does not isolate the process from other side effects.
- The substitutes are inert: they record an attempt summary and raise
  ``ForbiddenOperationError``. They never call the original primitive, so
  exercising them cannot expose any real process to a real operation.

The guard is independent of the qualification gateway backend; it is used
only by the deterministic test harness, and must be installed and verified
BEFORE the qualification code is loaded or executed (fail-closed
precondition, assignment F03).
"""

from __future__ import annotations

import os
import subprocess
from typing import Callable, Dict, List, Tuple

__all__ = [
    "ForbiddenOperationError",
    "FORBIDDEN_SYMBOLS",
    "install_guard",
    "remove_guard",
    "guard_active",
    "verify_installation",
    "installed_substitutes",
    "intercepted_attempts",
    "reset_interceptions",
    "restoration_verified",
]


class ForbiddenOperationError(RuntimeError):
    """Raised when a forbidden process operation is attempted."""


# (module, attribute) pairs covering process creation and signalling
# primitives reachable from the qualification harness.
FORBIDDEN_SYMBOLS: Tuple[Tuple[str, str], ...] = (
    ("os", "kill"),
    ("os", "killpg"),
    ("os", "fork"),
    ("os", "forkpty"),
    ("os", "posix_spawn"),
    ("os", "execv"),
    ("os", "execvp"),
    ("os", "execve"),
    ("os", "system"),
    ("os", "popen"),
    ("subprocess", "Popen"),
    ("subprocess", "run"),
)

_MODULES: Dict[str, object] = {"os": os, "subprocess": subprocess}

_ORIGINALS: Dict[str, Callable] = {}
_SUBSTITUTES: Dict[str, Callable] = {}
_INTERCEPTED: List[dict] = []
_INSTALLED: bool = False


def _summarize(args: tuple, kwargs: dict) -> str:
    """Inert, bounded, best-effort summary of an intercepted call.

    The summary is recorded for evidence only; it is never used to invoke
    anything. Bounded and non-sensitive by construction (truncated repr).
    """
    try:
        rendered = repr((args, sorted(kwargs.items())))
    except Exception:
        rendered = "<unrepresentable arguments>"
    return rendered[:200]


def _make_substitute(name: str) -> Callable:
    def _substitute(*args, **kwargs):
        # Inert recording/denying substitute: record, then refuse.
        # The original primitive is NEVER called.
        _INTERCEPTED.append({"operation": name, "args": _summarize(args, kwargs)})
        raise ForbiddenOperationError(
            f"forbidden process operation attempted: {name}"
        )

    _substitute.__name__ = f"guard_substitute_{name.replace('.', '_')}"
    _substitute.__qualname__ = _substitute.__name__
    return _substitute


def install_guard() -> None:
    """Install inert recording/denying substitutes for forbidden symbols.

    Idempotent. Stores the original callables for restoration. After
    installation, ``verify_installation`` must report every symbol as
    covered before any qualification code is loaded or executed.
    """
    global _INSTALLED
    if _INSTALLED:
        return

    _ORIGINALS.clear()
    _SUBSTITUTES.clear()
    for module_name, attr in FORBIDDEN_SYMBOLS:
        name = f"{module_name}.{attr}"
        module = _MODULES[module_name]
        original = getattr(module, attr)
        substitute = _make_substitute(name)
        _ORIGINALS[name] = original
        _SUBSTITUTES[name] = substitute
        setattr(module, attr, substitute)

    _INSTALLED = True


def remove_guard() -> None:
    """Restore the original primitives. Call only after all guarded code
    has finished executing; nothing real is invoked afterwards."""
    global _INSTALLED
    if not _INSTALLED:
        return

    for name, original in _ORIGINALS.items():
        module_name, attr = name.split(".", 1)
        setattr(_MODULES[module_name], attr, original)

    _ORIGINALS.clear()
    _SUBSTITUTES.clear()
    _INSTALLED = False


def guard_active() -> bool:
    return _INSTALLED


def verify_installation() -> Dict[str, bool]:
    """Verify that every forbidden symbol is currently bound to its
    installed inert substitute (identity check; no primitive is called).

    Returns ``{name: covered}``. Coverage is complete only when every
    value is True. This is the fail-closed installation/coverage check
    required before executing qualification code (F03).
    """
    report: Dict[str, bool] = {}
    for module_name, attr in FORBIDDEN_SYMBOLS:
        name = f"{module_name}.{attr}"
        current = getattr(_MODULES[module_name], attr, None)
        report[name] = _INSTALLED and current is _SUBSTITUTES.get(name)
    return report


def installed_substitutes() -> Dict[str, Callable]:
    """Return the installed inert substitutes (copy). Exercising these
    directly is safe: they record and refuse without touching the
    original primitives."""
    return dict(_SUBSTITUTES)


def intercepted_attempts() -> List[dict]:
    """Return a copy of the recorded interception attempts."""
    return [dict(entry) for entry in _INTERCEPTED]


def reset_interceptions() -> None:
    _INTERCEPTED.clear()


def restoration_verified() -> bool:
    """True when the guard is inactive and no forbidden symbol is still
    bound to a substitute."""
    if _INSTALLED:
        return False
    for module_name, attr in FORBIDDEN_SYMBOLS:
        current = getattr(_MODULES[module_name], attr, None)
        if current in _SUBSTITUTES.values():
            return False
    return True