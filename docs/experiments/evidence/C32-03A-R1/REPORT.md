# C32-03A-R1 Evidence Report

Baseline: 7815dbabac38378e6d79dada428891affa44c6a1. Review-Status: PENDING (C32-03A-Q).
Inference launches: 0. Metal dispatches: 0 (harness built without COLI_METAL).

## Results
* Python: 69/69 tests pass (python_tests.log): original 33, native consumer 12, R1 integrity negative controls (F02/F03/F04) 24.
* Native model-free harness: 4 configurations (normal, ASan/UBSan; Q36_GQ_ZC=0, 1), failing checks: 0. Raw JSONL in raw/.
* Native producer/consumer agree on schema and identity (test_native.py consumes the real native output).

## Findings closed
F01 native integration; F02 parent identity reconciliation; F03 sequential timing / union coverage <= 100%; F04 overflow -> partial_diagnostic; F05 scope narrowed (see docs/experiments/C32_03A_RESEARCH.md); F06 campaign revised, not executed; F07 deficiency recorded in handover, SHA256SUMS published.

## Unqualified
Real-model prefill, Metal path, multithreaded production timing, observer overhead, cross-host invariance, cooperative profitability.
