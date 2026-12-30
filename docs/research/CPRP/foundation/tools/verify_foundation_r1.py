#!/usr/bin/env python3
"""CPRP-01-F-R2 foundation verification — strengthened per R2 findings 2-4.

Validates the PUBLISHED derived artifacts against the raw inventory (F2), fails
closed when required evidence files are absent (F3), and ships a negative-control
mode proving the checks reject seeded defects (F4):

    python3 verify_foundation_r1.py <foundation-dir> <repo-root>                 # normal run
    python3 verify_foundation_r1.py <foundation-dir> <repo-root> --negative-controls

Normal run exit 0 = all checks pass. Negative-control run exit 0 = every seeded
defect was REJECTED (its targeted check failed), i.e. the suite has teeth.

Reads only: published foundation artifacts, c/{ggml_quants.h,idot.h,qwen36.c},
and historical evidence records under docs/experiments/evidence/C32-01B/live/.
No model-file access, no inference, no Metal, no downloads.
"""
import json
import os
import re
import shutil
import sys
import tempfile

REQUIRED_FOUNDATION_FILES = [
    "inventories/model-gguf-header.json",
    "inventories/model-inventory.json",
    "inventories/model-inventory.md",
    "inventories/coverage-matrix.csv",
    "inventories/coverage-matrix.md",
    "inventories/evidence-registry.json",
    "inventories/computational-atlas.md",
    "inventories/memory-state-atlas.md",
]
REQUIRED_REPO_FILES = [
    "c/ggml_quants.h", "c/idot.h", "c/qwen36.c",
    "docs/experiments/evidence/C32-01B/live/A1/gateway.log",
    "docs/experiments/evidence/C32-01B/live/A1/observer.json",
    "docs/experiments/evidence/C32-01B/live/ledger.jsonl",
]

class Checks:
    def __init__(self):
        self.n = 0
        self.failures = []
    def check(self, name, ok, detail=""):
        self.n += 1
        if not ok:
            self.failures.append(name)
        print(f"[{'PASS' if ok else 'FAIL'}] {name}" + (f" — {detail}" if detail else ""))
    def require_file(self, path, label):
        ok = os.path.isfile(path)
        self.check(f"required file present (fail closed): {label}", ok, path if not ok else "")
        return ok

def recompute(header):
    """Recompute per-layer records and mutually exclusive components from the raw header dump."""
    tensors = header["tensors"]
    EXP = ("ffn_gate_exps", "ffn_up_exps", "ffn_down_exps")
    EMBED = ("token_embd.weight", "output.weight")
    comp = dict(experts_0_39=0, experts_40=0, dense_40=0, embed_out=0, dense_0_39=0)
    per_layer, quant = {}, {}
    for t in tensors:
        n, name = t["data_bytes"], t["name"]
        if name in EMBED:
            comp["embed_out"] += n
            continue
        m = re.match(r"blk\.(\d+)\.", name)
        if not m:
            comp["dense_0_39"] += n
            continue
        blk = int(m.group(1))
        rec = per_layer.setdefault(blk, {"expert": 0, "dense": 0, "n": 0})
        rec["n"] += 1
        qm = re.match(r"blk\.(\d+)\.(ffn_gate_exps|ffn_up_exps|ffn_down_exps)\.", name)
        if qm:
            quant.setdefault(blk, {})[qm.group(2)] = t["type_name"]
            rec["expert"] += n
            comp["experts_40" if blk == 40 else "experts_0_39"] += n
        else:
            rec["dense"] += n
            comp["dense_40" if blk == 40 else "dense_0_39"] += n
    for blk, rec in per_layer.items():
        rec["total"] = rec["expert"] + rec["dense"]
    return comp, per_layer, quant

def run_checks(foundation, repo):
    c = Checks()
    # ---------- F3: fail closed on missing required files ----------
    for rel in REQUIRED_FOUNDATION_FILES:
        c.require_file(os.path.join(foundation, rel), rel)
    for rel in REQUIRED_REPO_FILES:
        c.require_file(os.path.join(repo, rel), rel)
    if c.failures:
        return c  # missing inputs: every downstream check would be meaningless

    header = json.load(open(f"{foundation}/inventories/model-gguf-header.json"))
    inv = json.load(open(f"{foundation}/inventories/model-inventory.json"))
    inv_md = open(f"{foundation}/inventories/model-inventory.md").read()
    atlas = open(f"{foundation}/inventories/computational-atlas.md").read()
    csv_text = open(f"{foundation}/inventories/coverage-matrix.csv").read()
    reg = json.load(open(f"{foundation}/inventories/evidence-registry.json"))

    # ---------- raw-inventory reconciliation ----------
    acct = header["accounting"]
    c.check("raw: tensor total == 11,808,408,064", acct["sum_tensor_data_bytes"] == 11808408064)
    c.check("raw: file size == 11,819,399,456", acct["file_size"] == 11819399456)
    comp, per_layer, quant = recompute(header)
    comp_sum = sum(comp.values())
    c.check("raw: mutually exclusive components sum == tensor total",
            comp_sum == acct["sum_tensor_data_bytes"], str(comp_sum))
    c.check("raw: dense block-40 == 31,053,824 (F03 figure)", comp["dense_40"] == 31053824)
    c.check("raw: experts 0-39 == 9,799,991,296", comp["experts_0_39"] == 9799991296)
    c.check("raw: all 41 blocks present", sorted(per_layer) == list(range(41)))

    # ---------- F2: published JSON vs raw recomputation ----------
    KEY_MAP = {  # published long keys <-> recomputation keys
        "experts_0_39": "routed_expert_tensors_layers_0_39",
        "experts_40": "routed_expert_tensors_block_40_nextn",
        "dense_40": "dense_tensors_block_40_nextn",
        "embed_out": "token_embd_plus_output",
        "dense_0_39": "dense_tensors_layers_0_39",
    }
    pub = inv["byte_accounting"]["mutually_exclusive_components"]
    for short, long in KEY_MAP.items():
        c.check(f"F2: published component {long} == recomputed {comp[short]}",
                pub.get(long) == comp[short], str(pub.get(long)))
    c.check("F2: published component_sum == tensor total",
            inv["byte_accounting"]["component_sum"] == acct["sum_tensor_data_bytes"])
    pub_pl = inv["quantization_mix"]["per_layer"]
    c.check("F2: published per-layer record count == 41", len(pub_pl) == 41, str(len(pub_pl)))
    pub_ids = [rec["block"] for rec in pub_pl]
    c.check("F2: published per-layer inventory has exactly one record for each block 0..40",
            len(pub_ids) == 41 and sorted(pub_ids) == list(range(41)) and len(set(pub_ids)) == 41,
            f"ids={pub_ids}")
    pl_bad = []
    for rec in pub_pl:
        blk = rec["block"]
        exp = (quant[blk]["ffn_gate_exps"], quant[blk]["ffn_up_exps"], quant[blk]["ffn_down_exps"])
        got = (rec["gate"], rec["up"], rec["down"])
        if got != exp or rec["expert_bytes"] != per_layer[blk]["expert"] \
           or rec["dense_bytes"] != per_layer[blk]["dense"] or rec["total_bytes"] != per_layer[blk]["total"]:
            pl_bad.append(blk)
    c.check("F2: all 41 published per-layer records match raw recomputation (types + bytes)",
            not pl_bad, str(pl_bad))
    expected_mix = {}
    for b in list(range(0, 34)) + [35, 36, 37]:
        expected_mix[b] = ("IQ2_XXS", "IQ2_XXS", "IQ3_XXS")
    expected_mix[34] = expected_mix[38] = ("IQ2_XXS", "IQ2_XXS", "IQ4_XS")
    expected_mix[39] = ("IQ2_S", "IQ2_S", "IQ4_XS")
    expected_mix[40] = ("Q2_K", "Q2_K", "Q3_K")
    mix_bad = [b for b, e in expected_mix.items()
               if (quant[b]["ffn_gate_exps"], quant[b]["ffn_up_exps"], quant[b]["ffn_down_exps"]) != e]
    c.check("F2: per-block quant mix matches published claims (34-40 individually)", not mix_bad, str(mix_bad))

    # ---------- F2: published Markdown vs JSON/raw ----------
    for short, long in KEY_MAP.items():
        c.check(f"F2: inventory MD carries component figure {long}={comp[short]:,}", f"{comp[short]:,}" in inv_md)
    sec = inv_md.split("Per-layer quantization mix", 1)[-1].split("## 4.", 1)[0]
    blocks_in_md = set(re.findall(r"^\| (\d+)", sec, re.M))
    c.check("F2: inventory MD per-layer table covers blocks 0..40",
            set(str(b) for b in range(41)) <= blocks_in_md,
            f"missing: {sorted(set(str(b) for b in range(41)) - blocks_in_md)}")

    # ---------- F2: stale-classification detection (CSV + registry JSON) ----------
    u7 = next((l for l in csv_text.split("\n") if l.startswith("uncertainty,U7,")), "")
    u8 = next((l for l in csv_text.split("\n") if l.startswith("uncertainty,U8,")), "")
    c.check("F2: CSV U7 classification is PARTIAL with C32-01B anchor (not stale INDETERMINATE)",
            "PARTIAL" in u7 and "C32-01B" in u7, u7[:90])
    c.check("F2: CSV U8 classification is PARTIAL with 824-miss evidence (not stale)",
            "PARTIAL" in u8 and "824" in u8, u8[:90])
    c.check("F2: evidence-registry.json contains the C32-01B live entry",
            any(e.get("id") == "C32-01B-live" for e in reg["entries"]))
    stale_phrases = ["no run record in repo", "none inspected here",
                     "Actual per-run expert cache capacity, hit/miss rates, stall share on target host"]
    reg_text = json.dumps(reg)
    c.check("F2: evidence-registry.json free of stale 'unavailable' phrasing",
            not any(p in reg_text for p in stale_phrases))
    inv_text = json.dumps(inv)
    c.check("F2: model-inventory.json free of stale 'none inspected here' phrasing",
            "none inspected here" not in inv_text)
    reg_md = open(f"{foundation}/inventories/evidence-registry.md").read()
    report = open(f"{foundation}/foundation-report.md").read()
    c22_entries = [e for e in reg["entries"] if e.get("id") == "C22"]
    c22_json_ok = bool(c22_entries) and all(
        "gq_rows_f8 is x86-only" in e.get("applicability", "") and
        "generic ARM unpack" in e.get("applicability", "")
        for e in c22_entries
    )
    c.check("F2: evidence-registry.json C22 rejects gq_rows_f8 for ARM S>1",
            c22_json_ok)
    c.check("F2: evidence-registry.md C22 matches the ARM-generic S>1 claim",
            "C22" in reg_md and "generic ARM unpack" in reg_md and "gq_rows_f8 is x86-only" in reg_md)
    c.check("F2: foundation-report.md U7 is PARTIAL with C32-01B evidence",
            "U7 (routing predictability granularity) is upgraded to PARTIAL" in report and
            "C32-01B live evidence" in report)

    # ---------- F2: published dispatch claims vs source predicates ----------
    quants_h = open(f"{repo}/c/ggml_quants.h").read()
    idot_h = open(f"{repo}/c/idot.h").read()
    q36_c = open(f"{repo}/c/qwen36.c").read()
    c.check("F2: atlas states GQ_F8_ON x86-only guard (2832-2833)",
            "2832-2833" in atlas and "x86-only" in atlas)
    c.check("F2: atlas marks gq_rows_f8 as not compiled on the target",
            re.search(r"gq_rows_f8[^.]*x86-only|gq_rows_f8[^.]*not compiled on (the )?target", atlas) is not None)
    c.check("F2: atlas explicitly identifies IQ4_XS generic ARM path for layers 34/38/39",
            "IQ4_XS" in atlas and "34, 38, 39" in atlas and "generic unpack" in atlas)
    c.check("F2: atlas identifies layer-39 IQ2_S S>1 generic path",
            "IQ2_S" in atlas and re.search(r"IQ2_S[^.]*S ?> ?1|S> ?1[^.]*IQ2_S|fused IQ2_S kernel requires", atlas) is not None)
    c.check("F2: source GQ_F8_ON guard is AVX2+FMA+F16C (x86-only)",
            re.search(r"#if defined\(__AVX2__\) && defined\(__FMA__\) && defined\(__F16C__\)\s*\n#define GQ_F8_ON 1", quants_h) is not None)
    c.check("F2: source GQ_R16_ON guard is VNNI512/AVX2 (x86-only)",
            re.search(r"#if defined\(GQ_VNNI512\) \|\| defined\(GQ_R16_AVX2\)\s*\n#define GQ_R16_ON 1", quants_h) is not None)
    c.check("F2: source IDOT_R16 guard is __AVX2__ (x86-only)",
            re.search(r"#if defined\(__AVX2__\)\s*\n#define IDOT_R16 1", idot_h) is not None)
    c.check("F2: source ARM fused branch guard present",
            re.search(r"#if defined\(__ARM_NEON\) && defined\(__aarch64__\) && !defined\(__AVX2__\)", quants_h) is not None)
    c.check("F2: source C18 decode-once gate present",
            re.search(r"if \(a->S > 1 && \(t == GQ_IQ2_XXS \|\| t == GQ_IQ3_XXS\) && gq_dec1\(\) && I <= 16384\)", quants_h) is not None)
    c.check("F2: source u=8 branch requires gq_f8_ok (unavailable on ARM)",
            re.search(r"I % 8 == 0 && D % 8 == 0 && gq_f8_ok\(gx->hg, D\) && gq_f8_ok\(gx->hu, D\) && gq_f8_ok\(gx->hd, I\) \? 8 : 1", q36_c) is not None)
    c.check("F2: source NEON idot kernels present",
            'IDOT_KERNEL "neon-i8mm"' in idot_h and 'IDOT_KERNEL "neon"' in idot_h)

    # ---------- F4/F3: historical evidence content (fail closed: files required above) ----------
    log = open(f"{repo}/docs/experiments/evidence/C32-01B/live/A1/gateway.log").read()
    c.check("F4: A1 gateway.log records cache=8/layer ctx=80000", "cache=8/layer" in log and "ctx=80000" in log)
    c.check("F4: A1 gateway.log records pilot=0", "pilot=0" in log)
    c.check("F4: A1 gateway.log contains c32_econ_call records with selected experts",
            '"kind":"c32_econ_call"' in log and '"selected_experts"' in log)
    obs = json.load(open(f"{repo}/docs/experiments/evidence/C32-01B/live/A1/observer.json"))
    hits = sum(1 for x in obs["calls"] for h in x.get("cache_hit", []) if h)
    misses = sum(1 for x in obs["calls"] for m in x.get("cache_miss", []) if m)
    c.check("F4: A1 observer.json cache observations (hit=0, miss>0 at cap=8/layer)",
            hits == 0 and misses > 0, f"hit={hits} miss={misses} calls={obs['call_count']}")
    ledger_first = json.loads(open(f"{repo}/docs/experiments/evidence/C32-01B/live/ledger.jsonl").readline())
    stable = ledger_first.get("identity", {}).get("stable", {})
    sha = inv["file_identity"]["sha256"]
    c.check("F4/F5: ledger init gguf_sha256 == published hash", stable.get("gguf_sha256") == sha)
    cfg = stable.get("configuration", {})
    c.check("F4: ledger records runtime configuration (OMP=6, MTP=0)",
            cfg.get("OMP_NUM_THREADS") == "6" and cfg.get("Q36_MTP") == "0")

    # ---------- F5: provenance ----------
    c.check("F5: published SHA-256 == fresh-session full-file hash record",
            sha == "627e2b05f83088448e27861ec392d56efc2b178783cae5adfa4ad2d988441203", sha)
    prov = inv["file_identity"].get("sha256_provenance", {})
    c.check("F5: provenance records fresh full-file mode + cross-validation sources",
            "fresh" in prov.get("mode", "") and len(prov.get("cross_validation", [])) >= 3)
    hist_hits = sum(1 for p in ["evidence/C31-01B-R3/A/identity.json",
                                "evidence/C31-04B/implementation_identity.json",
                                "evidence/C31-04B/preflight_result.json"]
                    if os.path.isfile(os.path.join(repo, p)) and sha in open(os.path.join(repo, p)).read())
    c.check("F5: hash independently present in >=2 historical qualified records", hist_hits >= 2, str(hist_hits))
    return c

# ---------- F4: negative controls ----------
def make_nc_env(foundation, repo):
    """Temp copy of the foundation plus a minimal repo skeleton (symlinked sources,
    copied C32-01B evidence) so mutations can target either tree."""
    tmp = tempfile.mkdtemp(prefix="cprp01f-nc-")
    dst = os.path.join(tmp, "foundation")
    shutil.copytree(foundation, dst)
    rrepo = os.path.join(tmp, "repo")
    os.makedirs(os.path.join(rrepo, "c"), exist_ok=True)
    os.makedirs(os.path.join(rrepo, "docs/experiments/evidence"), exist_ok=True)
    for f in ["c/ggml_quants.h", "c/idot.h", "c/qwen36.c"]:
        os.symlink(os.path.abspath(os.path.join(repo, f)), os.path.join(rrepo, f))
    shutil.copytree(os.path.join(repo, "docs/experiments/evidence/C32-01B"),
                    os.path.join(rrepo, "docs/experiments/evidence/C32-01B"))
    os.makedirs(os.path.join(rrepo, "evidence"), exist_ok=True)
    for f in ["evidence/C31-01B-R3/A/identity.json",
              "evidence/C31-04B/implementation_identity.json",
              "evidence/C31-04B/preflight_result.json"]:
        src_f = os.path.abspath(os.path.join(repo, f))
        if os.path.isfile(src_f):
            dst_f = os.path.join(rrepo, f)
            os.makedirs(os.path.dirname(dst_f), exist_ok=True)
            os.symlink(src_f, dst_f)
    return dst, rrepo, tmp

def nc_missing_per_layer(foundation, repo):
    dst, rrepo, tmp = make_nc_env(foundation, repo)
    p = os.path.join(dst, "inventories/model-inventory.json")
    d = json.load(open(p)); d["quantization_mix"]["per_layer"] = []
    json.dump(d, open(p, "w"))
    return dst, rrepo, tmp, "NC1: missing published per-layer inventory", \
           lambda f: any("per-layer records match raw" in x or "record count == 41" in x for x in f)

def nc_wrong_component_total(foundation, repo):
    dst, rrepo, tmp = make_nc_env(foundation, repo)
    p = os.path.join(dst, "inventories/model-inventory.json")
    d = json.load(open(p))
    d["byte_accounting"]["mutually_exclusive_components"]["routed_expert_tensors_layers_0_39"] += 1
    json.dump(d, open(p, "w"))
    return dst, rrepo, tmp, "NC2: incorrect published component total", \
           lambda f: any("published component routed_expert_tensors_layers_0_39" in x for x in f)

def nc_missing_evidence(foundation, repo):
    dst, rrepo, tmp = make_nc_env(foundation, repo)
    for rel in ["live/A1/observer.json", "live/A1/gateway.log", "live/ledger.jsonl"]:
        os.remove(os.path.join(rrepo, "docs/experiments/evidence/C32-01B", rel))
    return dst, rrepo, tmp, "NC3: missing historical evidence files", \
           lambda f: any("required file present" in x for x in f)

def nc_stale_classification(foundation, repo):
    dst, rrepo, tmp = make_nc_env(foundation, repo)
    p = os.path.join(dst, "inventories/coverage-matrix.csv")
    lines = open(p).read().split("\n")
    for i, l in enumerate(lines):
        if l.startswith("uncertainty,U7,"):
            lines[i] = ("uncertainty,U7,Routing predictability granularity,INDETERMINATE,"
                        "\"Trace hooks exist; no target traces inspected\",None,None,"
                        "Existing target trace with (layer expert time prompt) fields")
    open(p, "w").write("\n".join(lines))
    return dst, rrepo, tmp, "NC4a: stale machine-readable U7 classification", \
           lambda f: any("CSV U7 classification" in x for x in f)

def nc_stale_dispatch_claim(foundation, repo):
    dst, rrepo, tmp = make_nc_env(foundation, repo)
    p = os.path.join(dst, "inventories/computational-atlas.md")
    text = open(p).read()
    text = text.replace("x86-only", "available on all architectures")
    text = re.sub(r"\*\*Layers 34, 38, 39 — down projections \(IQ4_XS\)\*\*[^.]*\.", "", text)
    open(p, "w").write(text)
    return dst, rrepo, tmp, "NC4b: stale dispatch claims (x86-only/IQ4_XS removed)", \
           lambda f: any("IQ4_XS generic ARM path" in x or "GQ_F8_ON x86-only guard" in x for x in f)

def nc_duplicate_block_39(foundation, repo):
    dst, rrepo, tmp = make_nc_env(foundation, repo)
    p = os.path.join(dst, "inventories/model-inventory.json")
    d = json.load(open(p))
    records = d["quantization_mix"]["per_layer"]
    block38 = next(rec for rec in records if rec["block"] == 38)
    records[:] = [dict(block38) if rec["block"] == 39 else rec for rec in records]
    json.dump(d, open(p, "w"))
    return dst, rrepo, tmp, "NC5: block 39 replaced by duplicate block 38", \
           lambda f: any("exactly one record for each block 0..40" in x for x in f)

def nc_erroneous_c22_arm_claim(foundation, repo):
    dst, rrepo, tmp = make_nc_env(foundation, repo)
    p = os.path.join(dst, "inventories/evidence-registry.json")
    d = json.load(open(p))
    for entry in d["entries"]:
        if entry.get("id") == "C22":
            entry["applicability"] = "Target layer-39 gate/up IQ2_S covered at S=1; S>1 uses gq_rows_f8"
    json.dump(d, open(p, "w"))
    md = os.path.join(dst, "inventories/evidence-registry.md")
    text = open(md).read()
    text = text.replace(
        "S>1 uses the generic ARM unpack + `gq_dot_i8` path. gq_rows_f8 is x86-only",
        "S>1 uses gq_rows_f8"
    )
    open(md, "w").write(text)
    return dst, rrepo, tmp, "NC6: erroneous C22 ARM dispatch claim restored", \
           lambda f: any("evidence-registry.json C22" in x or "evidence-registry.md C22" in x for x in f)

def run_negative_controls(foundation, repo):
    controls = [nc_missing_per_layer, nc_wrong_component_total, nc_missing_evidence,
                nc_stale_classification, nc_stale_dispatch_claim,
                nc_duplicate_block_39, nc_erroneous_c22_arm_claim]
    all_rejected = True
    for factory in controls:
        fd, rrep, tmp, name, targeted = factory(foundation, repo)
        res = run_checks(fd, rrep)
        rejected = bool(res.failures) and targeted(res.failures)
        print(f"[{'REJECTED' if rejected else 'NOT-REJECTED'}] {name} "
              f"(checks={res.n}, failures={len(res.failures)}: {res.failures[:2]})")
        if not rejected:
            all_rejected = False
        shutil.rmtree(tmp, ignore_errors=True)
    print(f"\nNegative controls: {'ALL REJECTED — suite has teeth' if all_rejected else 'SOME DEFECTS ACCEPTED — suite too weak'}")
    return 0 if all_rejected else 1

def main():
    foundation = sys.argv[1] if len(sys.argv) > 1 else "docs/research/CPRP/foundation"
    repo = sys.argv[2] if len(sys.argv) > 2 else "."
    if "--negative-controls" in sys.argv:
        return run_negative_controls(foundation, repo)
    c = run_checks(foundation, repo)
    print(f"\n{c.n - len(c.failures)}/{c.n} checks passed.")
    if c.failures:
        print("FAILURES:", c.failures)
        return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
