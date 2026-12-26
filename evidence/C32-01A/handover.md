# C32-01A handover — append-only

Do not rewrite prior entries. Append a dated entry for each subsequent
authorized review or experiment.

## Entry 1 — bounded observer and screen preparation

- C32-01A observer implementation commit:
  `6603944e59f65a1b34e4e71a2ebf7fc416f8ce06`.
- Normal and sanitizer qualifications passed; the actual runner preflight
  passed without initializing the live campaign.
- Zero model launches and zero Metal dispatches were consumed.
- No source change expands C31 selection/eligibility or adds a scheduler,
  workforce policy, multiple-pair path, persistent worker, or C33 coordinator.
- The single recommended next experiment is the corrected C32-01B bounded
  four-launch profitability screen in
  `docs/experiments/C32_01A_EXPERIMENT_DESIGN_CORRECTION.md`.
- Independent review and fresh explicit owner authorization are required
  before campaign initialization or any model launch.
- Final remote target HEAD and archive checksum verification are maintained
  in the archive-root `PUBLICATION_VERIFICATION.md`; this repository
  handover is append-only and does not claim that a local-only verification
  file is a remote ref.

## Entry 2 — runner interval validation

- Follow-up implementation commit:
  `86b6315613742fe3ed99b9100f1be62a4e3393c6`.
- The isolated runner now rejects malformed parent/child interval
  containment, invalid selection/pair/continuation ordering, and canonical
  ownership-release spans outside their pair interval.
- The final seven runner fixtures and full C32 model-free normal and
  fail-fast ASan/UBSan qualification passed; the actual non-mutating
  preflight passed against runner SHA-256
  `d4f54b66163328905285318874284b70c3b68ed9a088fd13e23d47f78f768a40`.
- No model launch, Metal dispatch, live campaign initialization, or R3
  activity occurred.
- The sole recommended next experiment remains the authorized-for-review
  proposal, not execution: the corrected bounded C32-01B four-launch screen.
