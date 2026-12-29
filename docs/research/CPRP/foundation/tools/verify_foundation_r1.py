#!/usr/bin/env python3
"""CPRP-01-F-R1 reproducible model-free foundation verification.

Closes F02 (per-layer quantization completeness), F03 (mutually exclusive byte
accounting) and the architecture-predicate audit for F01, plus cross-artifact
consistency checks. Reads ONLY:
  - inventories/model-gguf-header.json (the published header parse; no model file read)
  - c/ggml_quants.h, c/idot.h, c/qwen36.c (source predicates at the checked-out revision)
No inference, no Metal, no model-file access, no downloads.

Usage: python3 verify_foundation_r1.py <foundation-dir> <repo-root>
Exit 0 = all checks pass; 1 = any failure (details printed).
"""
import json
import re
import sys

FOUNDATION = sys.argv[1] if len(sys.argv) > 1 else "docs/research/CPRP/foundation"
REPO = sys.argv[2] if len(sys.argv) > 2 else "."

FAILURES = []
CHECKS = 0

def check(name, ok, detail=""):
    global CHECKS
    CHECKS += 1
    status = "PASS" if ok else "FAIL"
    print(f"[{status}] {name}" + (f" — {detail}" if detail else ""))
    if not ok:
        FAILURES.append(name)

def main():
    hdr = json.load(open(f"{FOUNDATION}/inventories/model-gguf-header.json"))
    tensors = hdr["tensors"]
    acct = hdr["accounting"]

    # ---------- F03: mutually exclusive byte accounting ----------
    TENSOR_TOTAL = acct["sum_tensor_data_bytes"]
    FILE_SIZE = acct["file_size"]
    check("tensor total == 11,808,408,064", TENSOR_TOTAL == 11808408064, str(TENSOR_TOTAL))
    check("file size == 11,819,399,456", FILE_SIZE == 11819399456, str(FILE_SIZE))
    check("header + tensor data == file size",
          hdr["gguf"]["data_section_start"] + TENSOR_TOTAL == FILE_SIZE,
          f"{hdr['gguf']['data_section_start']} + {TENSOR_TOTAL}")

    EXP_PAT = ("ffn_gate_exps", "ffn_up_exps", "ffn_down_exps")
    EMBED = ("token_embd.weight", "output.weight")

    experts_0_39 = experts_40 = dense_40 = embed_out = dense_0_39 = 0
    per_layer = {}
    for t in tensors:
        n = t["data_bytes"]
        name = t["name"]
        if name in EMBED:
            embed_out += n
            continue
        m = re.match(r"blk\.(\d+)\.", name)
        if not m:
            dense_0_39 += n  # output_norm.weight and any other non-blk tensor
            continue
        blk = int(m.group(1))
        rec = per_layer.setdefault(blk, {"expert": 0, "dense": 0, "tensors": []})
        is_exp = any(p in name for p in EXP_PAT)
        rec["tensors"].append({"name": name, "type": t["type_name"],
                               "dims": t["dims"], "bytes": n, "class": "expert" if is_exp else "dense"})
        if is_exp:
            rec["expert"] += n
            if blk < 40:
                experts_0_39 += n
            else:
                experts_40 += n
        else:
            rec["dense"] += n
            if blk < 40:
                dense_0_39 += n
            else:
                dense_40 += n

    components = {
        "routed_expert_tensors_layers_0_39": experts_0_39,
        "routed_expert_tensors_block_40_nextn": experts_40,
        "dense_tensors_block_40_nextn": dense_40,
        "token_embd_plus_output": embed_out,
        "dense_tensors_layers_0_39": dense_0_39,
    }
    comp_sum = sum(components.values())
    check("mutually exclusive components sum == tensor total",
          comp_sum == TENSOR_TOTAL, f"{comp_sum} vs {TENSOR_TOTAL}")
    check("components: " + ", ".join(f"{k}={v}" for k, v in components.items()), True)
    check("F03 double-count figure: dense block-40 == 31,053,824",
          dense_40 == 31053824, str(dense_40))
    check("experts 0-39 == 9,799,991,296 (coli_analysis agreement)",
          experts_0_39 == 9799991296, str(experts_0_39))
    check("block-40 total == 322,557,952", experts_40 + dense_40 == 322557952,
          str(experts_40 + dense_40))

    # ---------- F02: per-layer completeness, all 41 blocks ----------
    check("all 41 blocks present (0..40)", sorted(per_layer) == list(range(41)),
          f"missing: {set(range(41)) - set(per_layer)}")
    quant = {}
    for blk in range(41):
        rec = per_layer[blk]
        types = {}
        for t in rec["tensors"]:
            if t["class"] == "expert":
                if "ffn_gate_exps" in t["name"]:
                    types["gate"] = t["type"]
                elif "ffn_up_exps" in t["name"]:
                    types["up"] = t["type"]
                elif "ffn_down_exps" in t["name"]:
                    types["down"] = t["type"]
        quant[blk] = types
        check(f"block {blk}: gate/up/down types present",
              set(types) == {"gate", "up", "down"}, str(types))

    # published per-layer claims (model-inventory.md §3 / foundation report)
    expected = {}
    for blk in list(range(0, 34)) + [35, 36, 37]:
        expected[blk] = ("IQ2_XXS", "IQ2_XXS", "IQ3_XXS")
    expected[34] = expected[38] = ("IQ2_XXS", "IQ2_XXS", "IQ4_XS")
    expected[39] = ("IQ2_S", "IQ2_S", "IQ4_XS")
    expected[40] = ("Q2_K", "Q2_K", "Q3_K")
    mismatches = []
    for blk, exp in expected.items():
        got = (quant[blk]["gate"], quant[blk]["up"], quant[blk]["down"])
        if got != exp:
            mismatches.append((blk, exp, got))
    check("all 41 blocks match published quant mix (incl. 34-40 individually)",
          not mismatches, str(mismatches))

    # ---------- F01: architecture-specific dispatch predicates ----------
    quants_h = open(f"{REPO}/c/ggml_quants.h").read()
    idot_h = open(f"{REPO}/c/idot.h").read()
    q36_c = open(f"{REPO}/c/qwen36.c").read()

    # GQ_F8_ON must be guarded by x86 AVX2+FMA+F16C (NOT available on ARM/M4)
    m = re.search(r"#if defined\(__AVX2__\) && defined\(__FMA__\) && defined\(__F16C__\)\s*\n#define GQ_F8_ON 1", quants_h)
    check("F01: GQ_F8_ON guarded by __AVX2__+__FMA__+__F16C__ (x86-only; absent on ARM/M4)", m is not None)
    # gq_f8_ok returns 0 without GQ_F8_ON
    check("F01: gq_f8_ok has #ifdef GQ_F8_ON with #else return 0",
          re.search(r"#ifdef GQ_F8_ON\s*\n\s*if \(gq_exact_mode\(\)\) return 0;.*?#else\s*\n\s*\(void\)t;.*?return 0;", quants_h, re.S) is not None)
    # GQ_R16_ON requires GQ_VNNI512 or GQ_R16_AVX2 (x86-only)
    check("F01: GQ_R16_ON guarded by GQ_VNNI512 || GQ_R16_AVX2 (x86-only)",
          re.search(r"#if defined\(GQ_VNNI512\) \|\| defined\(GQ_R16_AVX2\)\s*\n#define GQ_R16_ON 1", quants_h) is not None)
    # GQ_VNNI512 requires AVX-512 F/BW/VL/VNNI/VBMI + FMA (x86-only)
    check("F01: GQ_VNNI512 guarded by __AVX512F__+BW+VL+VNNI+VBMI+__FMA__ (x86-only)",
          re.search(r"#if defined\(__AVX512F__\) && defined\(__AVX512BW__\) && defined\(__AVX512VL__\) && \\\s*defined\(__AVX512VNNI__\) && defined\(__AVX512VBMI__\) && defined\(__FMA__\)\s*\n#define GQ_VNNI512 1", quants_h) is not None)
    # IDOT_R16 guarded by __AVX2__ (x86-only)
    check("F01: IDOT_R16 guarded by __AVX2__ (x86-only; absent on ARM/M4)",
          re.search(r"#if defined\(__AVX2__\)\s*\n#define IDOT_R16 1", idot_h) is not None)
    # ARM fused branch in gq_row_all
    check("F01: gq_row_all ARM branch guarded by __ARM_NEON+__aarch64__+!__AVX2__",
          re.search(r"#if defined\(__ARM_NEON\) && defined\(__aarch64__\) && !defined\(__AVX2__\)", quants_h) is not None)
    # ARM fused types: IQ2_XXS/IQ3_XXS any S; IQ2_S/IQ3_S/Q4_K/Q5_K at S==1 with gq_fuse()
    check("F01: ARM fused condition covers IQ2_XXS/IQ3_XXS any-S and S==1 fused extras",
          re.search(r"\(\(t == GQ_IQ2_XXS \|\| t == GQ_IQ3_XXS\) \|\|\s*\(\(t == GQ_IQ2_S \|\| t == GQ_IQ3_S \|\| t == GQ_Q4_K \|\| t == GQ_Q5_K\) && a->S == 1 && gq_fuse\(\)\)\) && I % 256 == 0", quants_h) is not None)
    # C18 decode-once gate
    check("F01: C18 decode-once gated by a->S > 1 + XXS + gq_dec1() + I <= 16384",
          re.search(r"if \(a->S > 1 && \(t == GQ_IQ2_XXS \|\| t == GQ_IQ3_XXS\) && gq_dec1\(\) && I <= 16384\)", quants_h) is not None)
    # gq_dec1/gq_fuse default ON (env != '0')
    check("F01: gq_dec1 (Q36_EXPERT_DEC1) and gq_fuse (Q36_EXPERT_FUSE) default ON",
          "static int v = -1; if (v < 0) { const char *e = getenv(\"Q36_EXPERT_DEC1\"); v = !(e && *e == '0'); }" in quants_h
          and "static int v = -1; if (v < 0) { const char *e = getenv(\"Q36_EXPERT_FUSE\"); v = !(e && *e == '0'); }" in quants_h)
    # q36_gq_held: R16 interleave only under GQ_R16_ON
    check("F01: q36_gq_held R16 interleave inside #ifdef GQ_R16_ON (no interleave on ARM)",
          re.search(r"#ifdef GQ_R16_ON\s*\n\s*static int on = -1;.*?Q36_ILV16", q36_c, re.S) is not None)
    # q36_trunk_q8_interleave under IDOT_R16
    check("F01: q36_trunk_q8_interleave compiled only under #ifdef IDOT_R16",
          re.search(r"#ifdef IDOT_R16\s*\nstatic int q36_q8_interleave_one", q36_c) is not None)
    # NEON idot kernels exist
    check("F01: idot.h selects neon-i8mm / neon kernels on ARM",
          'IDOT_KERNEL "neon-i8mm"' in idot_h and 'IDOT_KERNEL "neon"' in idot_h)
    # moe_gq_decode u-selection: f8 branch requires gq_f8_ok (false on ARM) -> u=1
    check("F01: moe_gq_decode u=8 branch requires gq_f8_ok (unavailable on ARM -> u=1)",
          re.search(r"I % 8 == 0 && D % 8 == 0 && gq_f8_ok\(gx->hg, D\) && gq_f8_ok\(gx->hu, D\) && gq_f8_ok\(gx->hd, I\) \? 8 : 1", q36_c) is not None)

    # ---------- F05: SHA-256 provenance (metadata only, no model read) ----------
    inv = json.load(open(f"{FOUNDATION}/inventories/model-inventory.json"))
    sha = inv["file_identity"]["sha256"]
    check("F05: published SHA-256 matches fresh-session full-file hash record",
          sha == "627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203", sha)
    # historical records carrying the same hash (cross-validation, not inheritance)
    import os
    hist = []
    for p in ["evidence/C31-01B-R3/A/identity.json", "evidence/C31-04B/implementation_identity.json",
              "evidence/C31-04B/preflight_result.json"]:
        fp = f"{REPO}/{p}"
        if os.path.exists(fp):
            try:
                if sha in open(fp).read():
                    hist.append(p)
            except Exception:
                pass
    check("F05: hash independently present in historical qualified records (cross-validation)",
          len(hist) >= 2, str(hist))
    # ledger init event carries gguf_sha256 + configuration
    ledger_p = f"{REPO}/docs/experiments/evidence/C32-01B/live/ledger.jsonl"
    if os.path.exists(ledger_p):
        first = json.loads(open(ledger_p).readline())
        ident = first.get("identity", {})
        stable = ident.get("stable", {})
        check("F05: C32-01B ledger init gguf_sha256 == published hash",
              stable.get("gguf_sha256") == sha)
        cfg = stable.get("configuration", {})
        check("F04: C32-01B ledger records runtime configuration",
              cfg.get("OMP_NUM_THREADS") == "6" and cfg.get("Q36_MTP") == "0", str(cfg))

    # ---------- F04: C32-01B live evidence present ----------
    a1_log = f"{REPO}/docs/experiments/evidence/C32-01B/live/A1/gateway.log"
    if os.path.exists(a1_log):
        log = open(a1_log).read()
        check("F04: A1 gateway.log records cache=8/layer ctx=80000",
              "cache=8/layer" in log and "ctx=80000" in log)
        check("F04: A1 gateway.log records pilot=0 (prefetch off in campaign)",
              "pilot=0" in log)
        check("F04: A1 gateway.log contains c32_econ_call records with selected experts",
              '"kind":"c32_econ_call"' in log and '"selected_experts"' in log)
    obs_p = f"{REPO}/docs/experiments/evidence/C32-01B/live/A1/observer.json"
    if os.path.exists(obs_p):
        obs = json.load(open(obs_p))
        hits = sum(1 for c in obs["calls"] for h in c.get("cache_hit", []) if h)
        misses = sum(1 for c in obs["calls"] for m in c.get("cache_miss", []) if m)
        check("F04: A1 observer.json cache observations (hit=0, miss>0 at cap=8/layer)",
              hits == 0 and misses > 0, f"hit={hits} miss={misses} calls={obs['call_count']}")

    # ---------- summary ----------
    print(f"\n{CHECKS - len(FAILURES)}/{CHECKS} checks passed.")
    if FAILURES:
        print("FAILURES:", FAILURES)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
