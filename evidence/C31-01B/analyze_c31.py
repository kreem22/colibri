#!/usr/bin/env python3
"""Extract and analyze C31 diagnostic summary from serve.log."""
import json
import os
import sys

def extract_c31_summary(log_path):
    """Extract the c31_summary JSON from serve.log stderr."""
    if not os.path.exists(log_path):
        return None
    with open(log_path, 'r') as f:
        for line in f:
            if '"kind":"c31_summary"' in line:
                try:
                    return json.loads(line.strip())
                except json.JSONDecodeError:
                    continue
    return None

def analyze_summary(summary):
    """Analyze C31 diagnostic summary for decision-making."""
    if summary is None:
        return {"status": "missing", "reason": "c31_summary not found in serve.log"}
    
    attempts = summary.get('attempts', 0)
    completed = summary.get('completed_pairs', 0)
    refused = summary.get('refused', 0)
    postdispatch = summary.get('postdispatch_failures', 0)
    
    if attempts == 0:
        return {
            "status": "no_attempts",
            "attempts": 0,
            "completed_pairs": 0,
            "cooperative_groups": summary.get('cooperative_groups', 0),
            "canonical_after_pair_groups": summary.get('canonical_after_pair_groups', 0),
            "refused": refused,
            "postdispatch_failures": postdispatch,
            "reason": "no cooperative attempts detected (likely canonical mode or eligibility failure)"
        }
    
    if completed == 0:
        refusal_reasons = summary.get('refusal_reasons', {})
        return {
            "status": "no_cooperative_participation",
            "attempts": attempts,
            "completed_pairs": 0,
            "cooperative_groups": summary.get('cooperative_groups', 0),
            "canonical_after_pair_groups": summary.get('canonical_after_pair_groups', 0),
            "refused": refused,
            "postdispatch_failures": postdispatch,
            "refusal_reasons": refusal_reasons,
            "reason": "cooperative execution attempted but zero pairs completed"
        }
    
    return {
        "status": "success",
        "attempts": attempts,
        "completed_pairs": completed,
        "cooperative_groups": summary.get('cooperative_groups', 0),
        "canonical_after_pair_groups": summary.get('canonical_after_pair_groups', 0),
        "refused": refused,
        "postdispatch_failures": postdispatch,
        "prefill_attempts": summary.get('phase', {}).get('prefill', 0),
        "other_phase_attempts": summary.get('phase', {}).get('other', 0),
        "reason": "cooperative execution demonstrated"
    }

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: analyze_c31.py <serve.log>", file=sys.stderr)
        sys.exit(1)
    
    summary = extract_c31_summary(sys.argv[1])
    result = analyze_summary(summary)
    print(json.dumps(result, indent=2))