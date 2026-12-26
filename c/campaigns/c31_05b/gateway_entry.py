"""Benchmark-only launcher: observe existing Engine init/close without changing their logic."""
import functools
import json
import os
from pathlib import Path
import sys
import time

def install(cls, path):
    path=Path(path)
    def record(event, obj):
        proc=getattr(obj,"process",None)
        with path.open("a") as f:
            f.write(json.dumps({"event":event,"pid":getattr(proc,"pid",None),
                                "returncode":proc.poll() if proc is not None else None,
                                "time":time.time()})+"\n")
            f.flush();os.fsync(f.fileno())
    init,close=cls.__init__,cls.close
    @functools.wraps(init)
    def observed_init(self,*args,**kwargs):
        try:
            init(self,*args,**kwargs)
        except BaseException:
            record("init_failed",self)
            raise
        record("started",self)
    @functools.wraps(close)
    def observed_close(self,*args,**kwargs):
        try:
            result=close(self,*args,**kwargs)
        except BaseException:
            record("close_failed",self)
            raise
        record("closed",self)
        return result
    cls.__init__,cls.close=observed_init,observed_close

def main():
    path=Path(os.environ["C31_BENCH_LIFECYCLE"])
    # Exclusive creation; never replace an earlier observation.
    path.touch(exist_ok=False)
    root=Path(__file__).resolve().parents[3]
    sys.path.insert(0,str(root/"c"))
    sys.path.insert(0,str(root))
    import openai_server
    install(openai_server.Engine,path)
    from colibri.cli import main as serve
    serve()

if __name__=="__main__":
    main()
