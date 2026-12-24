#!/usr/bin/env python3
import json
import subprocess
import sys

exe = "c/qwen36"
for fixture in ("disabled", "enabled"):
    proc = subprocess.run(
        [sys.executable, "tools/c31_02a_r2_campaign_adapter.py",
         "--executable", exe, "--fixture", fixture,
         "--mode", "harmless-subprocess"],
        check=True, stdout=subprocess.PIPE, text=True,
    )
    result = json.loads(proc.stdout)
    assert result["exit_status"] == 0
    assert result["launch_initialized"] is False
    assert result["historical_campaign_untouched"] is True
    expected = "0:0" if fixture == "disabled" else "0:1"
    assert result["stdout"] == expected
print(json.dumps({"kind": "c31_campaign_adapter_fixture_test", "pass": True}))
