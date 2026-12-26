"""Exercise actual runner with real harmless gateway and client subprocesses."""
import json,os,sys,tempfile,unittest
from pathlib import Path
import runner as r
FIX=Path(__file__).with_name("fixture.py").resolve()
class Tests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.c=Path(self.temp.name)/"campaign"
        r.init(self.c,"fixture")
    def spec(self,mode="canonical",client="ok",identity="same",arm="A"):
        switches={"COLI_C31_DRY":"1" if arm=="B" else "0",
                  "COLI_C31_ACQUIRE":"1" if arm=="B" else "0"}
        return dict(gateway=[sys.executable,str(FIX),"gateway",mode],
                    client=[sys.executable,str(FIX),"client",client],cwd=FIX.parent,
                    env=dict(os.environ,PYTHONDONTWRITEBYTECODE="1",**switches),
                    switches=switches,
                    ready=lambda proc,p:"READY" in (p/"gateway.log").read_text(),
                    restored=lambda:True,preflight=lambda:{"identity":identity},
                    cooldown=0,window=30,shutdown=2,ready_timeout=.5,
                    workload_hash=r.WORKLOAD_HASH)
    def run_a(self,**kw):
        res=r.execute(self.c,"A",self.spec(arm="A",**kw),"fixture")
        self.assertTrue(res["ok"],res)
        return res
    def run_b(self,mode="positive",**kw):
        return r.execute(self.c,"B",self.spec(mode,arm="B",**kw),"fixture")
    def test_real_process_pair(self):
        a=self.run_a(); b=self.run_b()
        self.assertTrue(b["ok"],b)
        self.assertEqual(b["completed_pairs"],1)
        self.assertEqual(a["gateway_exit"],0)
        self.assertEqual(b["client_exit"],0)
        self.assertEqual(b["classification"],"participation_observed")
        self.assertEqual(b["completed_work"]["completed_pairs"],1)
        self.assertEqual(b["preparation_cost"]["loads"],2)
        self.assertEqual(len(b["native_prefill_timing"]["requests"]),5)
        self.assertFalse(b["performance_qualification"])
        self.assertNotEqual(a["gateway_pid"],b["gateway_pid"])
        with self.assertRaises(r.Refusal): self.run_b()
    def test_zero_participation(self):
        self.run_a(); b=self.run_b("zero")
        self.assertTrue(b["ok"],b); self.assertEqual(b["classification"],"no_participation")
        self.assertEqual(b["completed_work"]["completed_pairs"],0)
        self.assertFalse(b["performance_qualification"])
    def test_later_participation(self):
        self.run_a(); b=self.run_b("later")
        self.assertTrue(b["ok"],b)
        self.assertEqual(b["completed_work"]["completed_later"],1)
        self.assertEqual(b["completed_work"]["completed_acquisition_pairs"],1)
    def test_failure_diagnostics(self):
        for mode in ("postfail","nan","infinity","negative_time","invalid_coverage","malformed"):
            with self.subTest(mode=mode):
                with tempfile.TemporaryDirectory() as tmp:
                    old=self.c
                    self.c=Path(tmp)/"campaign"
                    r.init(self.c,"fixture")
                    self.run_a()
                    self.assertFalse(self.run_b(mode)["ok"])
                    self.c=old
    def test_explicit_arm_switches(self):
        a=self.spec(arm="A"); b=self.spec(arm="B")
        self.assertEqual(a["switches"],{"COLI_C31_DRY":"0","COLI_C31_ACQUIRE":"0"})
        self.assertEqual(b["switches"],{"COLI_C31_DRY":"1","COLI_C31_ACQUIRE":"1"})
        self.assertEqual(a["env"]["COLI_C31_DRY"],"0")
        self.assertEqual(a["env"]["COLI_C31_ACQUIRE"],"0")
        self.assertEqual(b["env"]["COLI_C31_DRY"],"1")
        self.assertEqual(b["env"]["COLI_C31_ACQUIRE"],"1")
        real_a=r.real_spec("A"); real_b=r.real_spec("B")
        self.assertNotIn("COLI_C31_PAIR_POLICY",real_a["env"])
        self.assertEqual(real_b["env"]["COLI_C31_PAIR_POLICY"],"adjacent")
        self.assertEqual(real_b["env"]["COLI_C31_DIAG"],"1")
        self.assertNotIn("COLI_C31_OPPORTUNITY_OBS",real_a["env"])
        self.assertNotIn("COLI_C31_OPPORTUNITY_OBS",real_b["env"])
        self.assertEqual(real_a["env"]["COLI_ENGINE"],real_b["env"]["COLI_ENGINE"])
    def test_slot_and_inflight_refusal_diagnostics(self):
        self.run_a(); b=self.run_b("allocation_refusals")
        self.assertTrue(b["ok"],b)
        self.assertEqual(b["classification"],"no_participation")
        self.assertEqual(b["completed_work"]["completed_pairs"],0)
        self.assertEqual(b["diagnostics"]["refusal_reasons"]["slot_alloc"],1)
        self.assertEqual(b["diagnostics"]["refusal_reasons"]["load_in_flight"],1)
        self.assertEqual(b["preparation_cost"]["rollbacks"],2)
    def test_duplicate_unchanged(self):
        self.run_a()
        snapshot={p:r.sha(p) for p in self.c.rglob("*") if p.is_file()}
        with self.assertRaises(r.Refusal): self.run_a()
        self.assertEqual(snapshot,{p:r.sha(p) for p in snapshot})
    def test_corrupt_ledger(self):
        l=self.c/"ledger.jsonl"; l.write_text("broken\n")
        with self.assertRaises(ValueError): self.run_a()
        self.assertEqual(l.read_text(),"broken\n")
    def test_interrupted_reservation(self):
        r.append(self.c,{"event":"reserve","arm":"A","time":1})
        with self.assertRaises(r.Refusal): self.run_a()
    def test_existing_attempt(self):
        (self.c/"A").mkdir()
        with self.assertRaises(r.Refusal): self.run_a()
    def test_lock(self):
        with r.locked(self.c):
            with self.assertRaises(BlockingIOError): self.run_a()
    def test_gateway_early_exit(self):
        a=r.execute(self.c,"A",self.spec("early_exit"),"fixture")
        self.assertFalse(a["ok"]);self.assertEqual(a["gateway_exit"],7)
        with self.assertRaises(r.Refusal): self.run_a()
    def test_health_timeout(self):
        a=r.execute(self.c,"A",self.spec("never_ready"),"fixture")
        self.assertFalse(a["ok"]); self.assertIn("readiness timeout",a["error"])
    def test_client_failure(self):
        a=r.execute(self.c,"A",self.spec(client="client_fail"),"fixture")
        self.assertFalse(a["ok"]); self.assertEqual(a["client_exit"],9)
    def test_missing_diagnostic(self):
        self.run_a(); self.assertFalse(self.run_b("missing")["ok"])
    def test_invalid_diagnostic(self):
        self.run_a(); self.assertFalse(self.run_b("invalid")["ok"])
    def test_invalid_canonical_continuation_diagnostic(self):
        self.run_a(); self.assertFalse(self.run_b("invalid_canonical")["ok"])
    def test_duplicate_diagnostic(self):
        self.run_a(); self.assertFalse(self.run_b("duplicate")["ok"])
    def test_unexpected_A_diagnostic(self):
        a=r.execute(self.c,"A",self.spec("positive"),"fixture")
        self.assertFalse(a["ok"])
    def test_identity_changed(self):
        self.run_a()
        with self.assertRaises(r.Refusal): self.run_b(identity="other")
        self.assertFalse((self.c/"B").exists())
    def test_wrong_arm(self):
        with self.assertRaises(r.Refusal): self.run_b()
    def test_content_mismatch(self):
        self.run_a(); self.assertFalse(self.run_b(client="mismatch")["ok"])
    def test_warm_request(self):
        a=r.execute(self.c,"A",self.spec(client="warm"),"fixture")
        self.assertFalse(a["ok"])
    def test_shutdown_failure(self):
        self.run_a(); b=self.run_b("shutdown_fail")
        self.assertFalse(b["ok"]);self.assertEqual(b["gateway_exit"],8)
    def test_engine_failure(self):
        self.run_a(); b=self.run_b("engine_fail")
        self.assertFalse(b["ok"]); self.assertEqual(b["gateway_exit"],0)
        self.assertIn("engine failure",b["error"])
    def test_prior_artifact_tamper(self):
        self.run_a()
        (self.c/"A"/"client.log").write_text("corrupted")
        with self.assertRaises(r.Refusal): self.run_b()
    def test_no_manifest_self_reference(self):
        self.run_a()
        for line in (self.c/"A"/"SHA256SUMS").read_text().splitlines():
            digest,name=line.split("  ",1)
            self.assertNotEqual(name,"SHA256SUMS")
            self.assertEqual(digest,r.sha(self.c/"A"/name))
if __name__=="__main__": unittest.main(verbosity=2)
