# C31-05B real-model participation observation

## Result and scope

The owner confirmed host availability and explicitly authorized the one
supervised two-arm campaign. Arm A and Arm B each reserved and consumed one
model-server launch. Both finished successfully within 347 seconds of the
supervised-window start; the ceiling was two launches and 60 minutes. The
live campaign and its raw artifacts remain at
`~/colibri/Colibri-Research-Archive/C31-05B/live/`.

Arm B completed **206 cooperative pairs**, comprising **3 prefix** and
**203 later-position** pairs. All 206 involved acquired experts. The historical
C31-04B observation recorded 3 completed pairs. These are observed counts,
not a statistical threshold, profitability determination or speedup claim.
One A/B pair does not establish performance qualification or C32 acceptance.

## Reconciliation

| B diagnostic | Count |
|---|---:|
| Grouped calls | 9,240 |
| Prefill / unsupported-phase calls | 240 / 9,000 |
| Prefill without / with candidates | 34 / 206 |
| Structural candidate instances | 1,223 |
| Selected prefix / later | 3 / 203 |
| Attempts / refusals / post-dispatch failures | 206 / 0 / 0 |
| Completed prefix / later / acquired pairs | 3 / 203 / 206 |
| Canonical groups before / after completed pairs | 6,944 / 28,391 |

Conservation holds: 9,240 = 240 + 9,000; 240 = 34 + 206;
206 = 3 + 203 = attempts = completed + refused + failed; completed acquired
206 <= completed 206. All refusal reasons were zero. Before/after selected
group totals equal the corresponding observed canonical counts.

Preparation accounting: 412 expert-access marks, 0 hits, 412 misses,
412 loads, 412 owned releases, 0 refusals and 0 rollbacks, across 206 timed
attempts. The aggregated 13.002 ms interval is **partial preparation time**,
not total acquisition or cooperation cost; its exact boundary is documented in
`c/campaigns/c31_05b/README.md`. These counters support the ownership-release
accounting; this observation did not independently inspect every live cache
slot or prove absence of all possible ownership defects.

## Correctness, lifecycle and restoration

All five request output SHA-256 digests, prompt SHA-256 digests, token counts,
and finish conditions matched between A, B and the pinned canonical manifest.
Each request was cold (`prefix_reuse_source=none`, zero reused prompt tokens)
and ended with `finish_reason=length`. This is digest-based output identity,
not an independent byte-by-byte trace of every intermediate computation.
Request-level identities and exact observations are in `observation.json`;
no prompt or generated text is published.

Both gateway, client and engine exit codes were 0; each lifecycle recorded one
engine start and clean close. The ledger contains exactly A reserve/finish
followed by B reserve/finish, both successful. The runner verified restoration,
and independent post-run hashes matched the initial prompt-cache and model-file
snapshots. Port 8001 was clear after execution; no model/inference process was
identified in the final process snapshot.

The CPU executable matched SHA-256
`155d9d887baddc0148a9e46cfc2a74ab3599b87e5c9b2bca9c685a6884b0aec2`.
No Metal dispatches were made. The normal-pressure watchdog recorded 61
samples per arm and no stop; swap used stayed at 256.88 MiB in the recorded
pre/post snapshots. Concurrent applications remained present, so timing
observations may be affected by host activity.

## Descriptive timings

Times are seconds except decode, shown as milliseconds/token and tokens/second.
Total is client wall time. These observations are descriptive only.

| Arm | Request | Prefill | TTFT | Decode ms/token | Decode tok/s | Total |
|---|---|---:|---:|---:|---:|---:|
| A | req-01-pattern | 12.782064 | 12.785324 | 66.756717 | 14.979766 | 25.606342 |
| A | req-02-pattern | 13.424292 | 13.427720 | 66.798104 | 14.970485 | 26.256521 |
| A | req-03-pattern | 13.474903 | 13.478308 | 69.042739 | 14.483782 | 26.737839 |
| A | req-04-natural | 3.484345 | 3.486906 | 74.064009 | 13.501835 | 10.599921 |
| A | req-05-natural | 2.431652 | 2.433882 | 61.625099 | 16.227154 | 8.352679 |
| B | req-01-pattern | 12.840420 | 12.843692 | 66.242792 | 15.095982 | 25.566286 |
| B | req-02-pattern | 13.647720 | 13.650352 | 63.037284 | 15.863628 | 25.756685 |
| B | req-03-pattern | 13.828796 | 13.831754 | 70.908996 | 14.102583 | 27.450474 |
| B | req-04-natural | 3.519375 | 3.522515 | 75.238967 | 13.290985 | 10.748745 |
| B | req-05-natural | 2.382901 | 2.385473 | 64.440627 | 15.518161 | 8.574773 |

For each pattern request, prompt/completion tokens were 560/192; for each
natural request, 73/96. Full prompt and output digests and unrounded timing
values appear in the machine-readable observation.
