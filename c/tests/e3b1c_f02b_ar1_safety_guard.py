#!/usr/bin/env python3
"""E3B1C-F02B-AR1 independent deterministic safety guard.

This guard is a TEST-SAFETY ENFORCEMENT mechanism, not a general security
sandbox. It patches forbidden process-creation and signalling primitives
so that any accidental call during deterministic qualification controls
raises immediately, preventing real process operations. It does NOT
prevent malicious code that avoids the patched symbols, and it does not
isolate the process from other side effects. The guarantee is limited to
rejecting the specific forbidden operations listed below.

The guard is independent of the qualification gateway backend; it is used
only by the deterministic test harness.
"""

from __future__ import annotations

import os
import subprocess
from typing import Callable, Dict, Tuple

__all__ = ["ForbiddenOperationError", "install_guard", "remove_guard", "guard_active"]


class ForbiddenOperationError(RuntimeError):
    """Raised when a forbidden process operation is attempted."""


_ORIGINALS: Dict[str, Callable] = {}
_INSTALLED: bool = False


def _forbidden(name: str):
    def _raise(*args, **kwargs):
        raise ForbiddenOperationError(
            f"forbidden process operation attempted: {name}"
        )

    return _raise


def install_guard() -> None:
    """Patch forbidden process-creation and signalling primitives.

    Patches: os.kill, os.killpg, os.fork, os.posix_spawn, os.execvp,
    os.execve, subprocess.Popen, subprocess.run.
    Stores original callables for restoration.
    """
    global _INSTALLED
    if _INSTALLED:
        return

    _ORIGINALS.clear()
    _ORIGINALS["os.kill"] = os.kill
    _ORIGINALS["os.killpg"] = os.killpg
    _ORIGINALS["os.fork"] = os.fork
    _ORIGINALS["os.posix_spawn"] = os.posix_spawn
    _ORIGINALS["os.execvp"] = os.execvp
    _ORIGINALS["os.execve"] = os.execve
    _ORIGINALS["subprocess.Popen"] = subprocess.Popen
    _ORIGINALS["subprocess.run"] = subprocess.run

    os.kill = _forbidden("os.kill")
    os.killpg = _forbidden("os.killpg")
    os.fork = _forbidden("os.fork")
    os.posix_spawn = _forbidden("os.posix_spawn")
    os.execvp = _forbidden("os.execvp")
    os.execve = _forbidden("os.execve")
    subprocess.Popen = _forbidden("subprocess.Popen")
    subprocess.run = _forbidden("subprocess.run")

    _INSTALLED = True


def remove_guard() -> None:
    """Restore original process-creation and signalling primitives."""
    global _INSTALLED
    if not _INSTALLED:
        return

    os.kill = _ORIGINALS.get("os.kill", os.kill)
    os.killpg = _ORIGINALS.get("os.killpg", os.killpg)
    os.fork = _ORIGINALS.get("os.fork", os.fork)
    os.posix_spawn = _ORIGINALS.get("os.posix_spawn", os.posix_spawn)
    os.execvp = _ORIGINALS.get("os.execvp", os.execvp)
    os.execve = _ORIGINALS.get("os.execve", os.execve)
    subprocess.Popen = _ORIGINALS.get("subprocess.Popen", subprocess.Popen)
    subprocess.run = _ORIGINALS.get("subprocess.run", subprocess.run)

    _ORIGINALS.clear()
    _INSTALLED = False


def guard_active() -> bool:
    return _INSTALLED
