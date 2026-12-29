#!/usr/bin/env python3
"""CPRP-01-F model-free GGUF header inspector.

Reads ONLY the GGUF header (magic, version, KV metadata, tensor info table)
of a local .gguf file. Opens the file read-only, never maps tensor data into
an engine, never launches inference, never touches Metal. Pure offline
inspection of an already-present local file.

Type names / block sizes mirror c/ggml_quants.h GQ_TYPES at baseline
68e944f86502584ec38ea9ff20386ee6ae6fa440 (verified by inspection; the
numeric IDs match the standard ggml/gguf type enum).

Usage: python3 gguf_header_inspect.py <file.gguf> <out.json>
"""
import json
import os
import struct
import sys

# From c/ggml_quants.h GQ_TYPES (name, block_size, bytes_per_block, supported)
GQ_TYPES = {
    0: ("F32", 1, 4, 1), 1: ("F16", 1, 2, 1), 2: ("Q4_0", 32, 18, 1),
    3: ("Q4_1", 32, 20, 1), 6: ("Q5_0", 32, 22, 1), 7: ("Q5_1", 32, 24, 1),
    8: ("Q8_0", 32, 34, 1), 9: ("Q8_1", 32, 36, 0), 10: ("Q2_K", 256, 84, 1),
    11: ("Q3_K", 256, 110, 1), 12: ("Q4_K", 256, 144, 1), 13: ("Q5_K", 256, 176, 1),
    14: ("Q6_K", 256, 210, 1), 15: ("Q8_K", 256, 292, 0), 16: ("IQ2_XXS", 256, 66, 1),
    17: ("IQ2_XS", 256, 74, 1), 18: ("IQ3_XXS", 256, 98, 1), 19: ("IQ1_S", 256, 50, 1),
    20: ("IQ4_NL", 32, 18, 1), 21: ("IQ3_S", 256, 110, 1), 22: ("IQ2_S", 256, 82, 1),
    23: ("IQ4_XS", 256, 136, 1), 24: ("I8", 1, 1, 0), 25: ("I16", 1, 2, 0),
    26: ("I32", 1, 4, 0), 27: ("I64", 1, 8, 0), 28: ("F64", 1, 8, 0),
    29: ("IQ1_M", 256, 56, 1), 30: ("BF16", 1, 2, 1), 34: ("TQ1_0", 256, 54, 1),
    35: ("TQ2_0", 256, 66, 1), 39: ("MXFP4", 32, 17, 1), 40: ("NVFP4", 64, 36, 1),
    41: ("Q1_0", 128, 18, 1), 42: ("Q2_0", 64, 18, 1),
}

KV_TYPES = {0: "u8", 1: "i8", 2: "u16", 3: "i16", 4: "u32", 5: "i32",
            6: "f32", 7: "bool", 8: "string", 9: "array", 10: "u64",
            11: "i64", 12: "f64"}
SCALAR_FMT = {0: "<B", 1: "<b", 2: "<H", 3: "<h", 4: "<I", 5: "<i",
              6: "<f", 7: "<?", 10: "<Q", 11: "<q", 12: "<d"}
SCALAR_SIZE = {0: 1, 1: 1, 2: 2, 3: 2, 4: 4, 5: 4, 6: 4, 7: 1,
               10: 8, 11: 8, 12: 8}


class Reader:
    def __init__(self, f, size):
        self.f = f
        self.size = size
        self.pos = 0

    def read(self, n):
        if n < 0 or self.pos + n > self.size:
            raise ValueError(f"read past EOF at {self.pos}+{n} (size {self.size})")
        self.f.seek(self.pos)
        b = self.f.read(n)
        if len(b) != n:
            raise ValueError("short read")
        self.pos += n
        return b

    def u32(self):
        return struct.unpack("<I", self.read(4))[0]

    def u64(self):
        return struct.unpack("<Q", self.read(8))[0]

    def string(self):
        n = self.u64()
        if n > self.size:
            raise ValueError("string length overflow")
        return self.read(n).decode("utf-8", errors="replace")

    def value(self, t, depth=0):
        if depth > 8:
            raise ValueError("array nesting too deep")
        if t == 8:
            return self.string()
        if t == 9:
            et = self.u32()
            n = self.u64()
            if n > (1 << 32):
                raise ValueError("array count too large")
            # Consume ALL elements to keep alignment; retain only a sample.
            if et == 8:
                first = [self.string() for _ in range(min(n, 8))]
                last = []
                if n > 16:
                    for _ in range(n - 12):
                        self.string()  # consume middle
                    last = [self.string() for _ in range(4)]
                elif n > 8:
                    for _ in range(n - 8):
                        last.append(self.string())
                return {"count": n, "first": first, "last": last,
                        "note": "string array sampled (all elements consumed)"}
            if et in SCALAR_SIZE:
                sz = SCALAR_SIZE[et]
                sample = []
                for i in range(min(n, 8)):
                    sample.append(struct.unpack(SCALAR_FMT[et], self.read(sz))[0])
                if n > 8:
                    self.f.seek(self.pos + (n - 8) * sz)
                    self.pos += (n - 8) * sz
                return {"count": n, "first": sample,
                        "note": "scalar array sampled (all elements consumed)"}
            raise ValueError(f"unsupported array element type {et}")
        if t in SCALAR_SIZE:
            return struct.unpack(SCALAR_FMT[t], self.read(SCALAR_SIZE[t]))[0]
        raise ValueError(f"unsupported KV type {t}")


def main():
    path, out_path = sys.argv[1], sys.argv[2]
    st = os.stat(path)
    with open(path, "rb") as f:
        r = Reader(f, st.st_size)
        magic = r.read(4)
        if magic != b"GGUF":
            raise ValueError(f"not a GGUF file: magic={magic!r}")
        version = r.u32()
        tensor_count = r.u64()
        kv_count = r.u64()
        if tensor_count > 10_000_000 or kv_count > 1_000_000:
            raise ValueError("implausible counts")

        kv = {}
        for _ in range(kv_count):
            key = r.string()
            t = r.u32()
            kv[key] = r.value(t)

        tensors = []
        for _ in range(tensor_count):
            name = r.string()
            n_dims = r.u32()
            if n_dims > 8:
                raise ValueError("too many dims")
            # GGUF v3: dimensions are uint64 (matches c/gguf.h gguf_rd_u64 dims
            # read at baseline 68e944f86, lines 237-250)
            dims = [r.u64() for _ in range(n_dims)]
            ttype = r.u32()
            offset = r.u64()
            tensors.append({"name": name, "dims": dims, "type_id": ttype,
                            "offset": offset})

        header_end = r.pos
        alignment = int(kv.get("general.alignment", 32))
        # tensor data section starts at header_end rounded up to alignment
        data_start = (header_end + alignment - 1) // alignment * alignment

        # enrich tensors with type name, block info, element count, byte size
        type_hist = {}
        total_tensor_bytes = 0
        for t in tensors:
            ti = GQ_TYPES.get(t["type_id"])
            t["type_name"] = ti[0] if ti else f"UNKNOWN({t['type_id']})"
            t["block_size"] = ti[1] if ti else None
            t["bytes_per_block"] = ti[2] if ti else None
            t["supported"] = ti[3] if ti else None
            nelem = 1
            for d in t["dims"]:
                nelem *= d
            t["nelem"] = nelem
            if ti and ti[1] > 0:
                t["nblocks"] = (nelem + ti[1] - 1) // ti[1]
                t["data_bytes"] = t["nblocks"] * ti[2]
            else:
                t["nblocks"] = None
                t["data_bytes"] = nelem * (ti[2] if ti else 4)
            total_tensor_bytes += t["data_bytes"]
            key = t["type_name"]
            h = type_hist.setdefault(key, {"count": 0, "bytes": 0, "elements": 0})
            h["count"] += 1
            h["bytes"] += t["data_bytes"]
            h["elements"] += nelem

        # offset continuity check
        max_end = 0
        gaps = []
        prev_end = None
        for t in sorted(tensors, key=lambda x: x["offset"]):
            end = t["offset"] + t["data_bytes"]
            if prev_end is not None and t["offset"] > prev_end:
                gaps.append({"after": prev_end, "before": t["offset"],
                             "gap": t["offset"] - prev_end})
            max_end = max(max_end, end)
            prev_end = max(prev_end or 0, end)

        out = {
            "inspector": "CPRP-01-F gguf_header_inspect.py (model-free, header-only)",
            "file": {
                "path": path,
                "size_bytes": st.st_size,
                "mtime_epoch": st.st_mtime,
                "inode": st.st_ino,
            },
            "gguf": {
                "version": version,
                "tensor_count": tensor_count,
                "kv_count": kv_count,
                "header_end_offset": header_end,
                "alignment": alignment,
                "data_section_start": data_start,
            },
            "metadata": kv,
            "type_histogram": type_hist,
            "accounting": {
                "sum_tensor_data_bytes": total_tensor_bytes,
                "max_tensor_end_offset": max_end,
                "data_section_start": data_start,
                "file_size": st.st_size,
                "bytes_after_last_tensor": st.st_size - (data_start + max_end),
                "offset_gaps": gaps[:20],
                "offset_gap_count": len(gaps),
            },
            "tensors": tensors,
        }
        with open(out_path, "w") as o:
            json.dump(out, o, indent=1)
        # console summary
        print(f"file: {path}")
        print(f"size: {st.st_size} bytes")
        print(f"gguf version: {version}, tensors: {tensor_count}, kv: {kv_count}")
        print(f"header_end: {header_end}, alignment: {alignment}, data_start: {data_start}")
        print("type histogram:")
        for k in sorted(type_hist, key=lambda k: -type_hist[k]["bytes"]):
            h = type_hist[k]
            print(f"  {k:10s} n={h['count']:6d} bytes={h['bytes']:13d} elems={h['elements']}")
        print(f"sum tensor data bytes: {total_tensor_bytes}")
        print(f"max tensor end: {data_start + max_end} (file size {st.st_size}, "
              f"tail {st.st_size - data_start - max_end})")
        print(f"offset gaps: {len(gaps)}")
        arch_keys = [k for k in kv if k.startswith("general.") or k.startswith("qwen")
                     or k.startswith("tokenizer.ggml.model") or "arch" in k]
        print("selected metadata keys:")
        for k in sorted(arch_keys):
            v = kv[k]
            sv = str(v)
            print(f"  {k} = {sv[:160]}")


if __name__ == "__main__":
    main()