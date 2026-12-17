#!/usr/bin/env python3
import os
import sys
import time

scenario = os.environ["SYNTH_SCENARIO"]
out = sys.stdout.buffer
READY = b"\x01\x01READY\x01\x01\n"
HANDSHAKE = READY + b"CAPS vision=0\nSTAT 0 0.00 0.0 1.45\n"
DONE = b"DONE 1 STAT 2 0.632 0.0 1.45 12 1 decode_engine_tokens=1\n"
RESPONSE = (b"ACCEPT 1 12\nDATA 1 2\n\n\n\nDATA 1 7\n<think>\n" + DONE +
            b"EMAP 0 0 \n")

def emit(data, delay=0):
    out.write(data)
    out.flush()
    if delay:
        time.sleep(delay)

def read_request():
    header = sys.stdin.buffer.readline()
    parts = header.split()
    assert parts[:3] == [b"SUBMIT", b"1", b"0"], header
    length = int(parts[3])
    payload = sys.stdin.buffer.read(length)
    assert len(payload) == length
    assert sys.stdin.buffer.read(1) == b"\n"

if scenario == "early_eof":
    sys.exit(0)
if scenario == "delayed":
    emit(READY, 0.08)
    emit(b"CAPS vision=0\n", 0.08)
    emit(b"STAT 0 0.00 0.0 1.45\n", 0.08)
else:
    emit(HANDSHAKE)
read_request()
if scenario == "fragmented":
    for byte in RESPONSE:
        emit(bytes([byte]), 0.0005)
elif scenario == "delayed":
    for line in RESPONSE.splitlines(keepends=True):
        emit(line, 0.06)
elif scenario == "eof":
    emit(b"ACCEPT 1 12\n")
elif scenario == "truncated":
    emit(b"ACCEPT 1 12\nDATA 1 7\n<thi")
elif scenario == "malformed_length":
    emit(b"ACCEPT 1 12\nDATA 1 nope\n")
elif scenario == "negative_length":
    emit(b"ACCEPT 1 12\nDATA 1 -1\n")
elif scenario == "wrong_accept":
    emit(b"ACCEPT 2 12\n")
elif scenario == "wrong_data":
    emit(b"ACCEPT 1 12\nDATA 2 1\nx\n")
elif scenario == "wrong_done":
    emit(b"ACCEPT 1 12\nDONE 2 STAT 2 0.0 0.0 1.45 12 1\n")
elif scenario == "missing_done":
    emit(b"ACCEPT 1 12\nDATA 1 2\n\n\n\n")
    time.sleep(10)
else:
    emit(RESPONSE)
