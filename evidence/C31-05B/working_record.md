# C31-05B working record

- Authorized baseline: `f2a6cdf9d6c81b1a0a145a0099e33041bd21149f`.
- C31-05A-R1 implementation: `afeb22359118e10fcb4179b56dadbe51142cc550`.
- Pinned CPU executable SHA-256:
  `155d9d887baddc0148a9e46cfc2a74ab3599b87e5c9b2bca9c685a6884b0aec2`.
- Actual preflight passed. The owner confirmed host availability and
  explicitly authorized initialization and one run each of A and B.
- The campaign was created once; ledger order is init, reserve A, successful
  finish A, reserve B, successful finish B. Two model-server launches were
  consumed; no retry or third launch occurred.
- A and B each processed five cold deterministic requests. Output hashes,
  prompt hashes, token counts and finish conditions matched each other and
  the pinned canonical identities. Request details are in `observation.json`.
- B: 206 completed pairs: 3 prefix, 203 later, 206 involving acquired experts;
  0 refusals and 0 post-dispatch failures. All diagnostic conservation
  equations passed. This compares to 3 historical completed pairs.
- Gateway, client and engine exited cleanly for each arm. The runner verified
  restoration; prompt-cache and model-file hashes matched after both arms.
- The pre-run host snapshot included IntelliJ IDEA, WebKit, Java, ChatGPT and
  Copilot processes. None was stopped. Memory pressure remained normal during
  both supervised arms; no post-run model/inference process was found.
- No source modifications, Metal dispatch, performance qualification, C32
  acceptance, feature merge, Brewer configuration/state change, CCTV campaign
  change, or R3 campaign/ledger change was made.

**STOP FOR INDEPENDENT REVIEW. This work is not self-accepted. R3 remains STOPPED.**
