from __future__ import annotations

import argparse
import collections
import socket
import struct
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path

HEADER = struct.Struct(">HHI")
MAX_DATAGRAM_BYTES = 1400


@dataclass
class Fragment:
    frame_id: int
    index: int
    total_bytes: int
    payload: bytes
    received_at: float


@dataclass
class PendingFrame:
    expected: int
    fragments: dict[int, bytes] = field(default_factory=dict)
    received_bytes: int = 0
    first_seen: float = 0.0
    last_seen: float = 0.0


@dataclass
class Stats:
    packets: int = 0
    payload_bytes: int = 0
    malformed: int = 0
    duplicates: int = 0
    conflicts: int = 0
    completed_frames: int = 0
    timed_out_frames: int = 0
    frame_jumps: int = 0


class Assembler:
    def __init__(self, timeout_s: float = 0.12, max_inflight: int = 8) -> None:
        self.timeout_s = timeout_s
        self.max_inflight = max_inflight
        self.pending: dict[int, PendingFrame] = {}
        self.stats = Stats()
        self.last_completed_id: int | None = None

    def expire(self, now: float) -> None:
        stale = [
            frame_id
            for frame_id, frame in self.pending.items()
            if now - frame.last_seen > self.timeout_s
        ]
        for frame_id in stale:
            del self.pending[frame_id]
            self.stats.timed_out_frames += 1

    def feed(self, datagram: bytes, now: float) -> bytes | None:
        self.stats.packets += 1
        self.expire(now)
        if len(datagram) <= HEADER.size or len(datagram) > MAX_DATAGRAM_BYTES:
            self.stats.malformed += 1
            return None

        frame_id, fragment_index, total_bytes = HEADER.unpack_from(datagram)
        payload = datagram[HEADER.size :]
        if total_bytes <= 0 or total_bytes > 16 * 1024 * 1024:
            self.stats.malformed += 1
            return None
        self.stats.payload_bytes += len(payload)

        frame = self.pending.get(frame_id)
        if frame is None:
            if len(self.pending) >= self.max_inflight:
                oldest = min(self.pending, key=lambda key: self.pending[key].first_seen)
                del self.pending[oldest]
                self.stats.timed_out_frames += 1
            frame = PendingFrame(expected=total_bytes, first_seen=now, last_seen=now)
            self.pending[frame_id] = frame

        if frame.expected != total_bytes:
            self.stats.conflicts += 1
            del self.pending[frame_id]
            return None

        existing = frame.fragments.get(fragment_index)
        if existing is not None:
            if existing == payload:
                self.stats.duplicates += 1
            else:
                self.stats.conflicts += 1
                del self.pending[frame_id]
            return None

        if frame.received_bytes + len(payload) > total_bytes:
            self.stats.malformed += 1
            del self.pending[frame_id]
            return None

        frame.fragments[fragment_index] = payload
        frame.received_bytes += len(payload)
        frame.last_seen = now
        if frame.received_bytes != total_bytes:
            return None

        complete = b"".join(frame.fragments[index] for index in sorted(frame.fragments))
        del self.pending[frame_id]
        if len(complete) != total_bytes:
            self.stats.malformed += 1
            return None

        if self.last_completed_id is not None:
            expected = (self.last_completed_id + 1) & 0xFFFF
            if frame_id != expected:
                self.stats.frame_jumps += 1
        self.last_completed_id = frame_id
        self.stats.completed_frames += 1
        return complete


def self_test() -> int:
    assembler = Assembler(timeout_s=0.1)
    header = lambda frame, index, total: HEADER.pack(frame, index, total)
    assert assembler.feed(header(7, 0, 6) + b"abc", 0.0) is None
    assert assembler.feed(header(7, 0, 6) + b"abc", 0.005) is None
    assert assembler.feed(header(7, 2, 6) + b"f", 0.01) is None
    assert assembler.feed(header(7, 1, 6) + b"de", 0.02) == b"abcdef"
    assert assembler.stats.duplicates == 1
    assert assembler.feed(b"\x00" * (MAX_DATAGRAM_BYTES + 1), 0.03) is None
    assert assembler.stats.malformed == 1
    assert assembler.feed(header(8, 0, 4) + b"ab", 0.04) is None
    assembler.expire(0.2)
    assert assembler.stats.timed_out_frames == 1
    print("probe self-test passed", assembler.stats)
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="RoboMaster 2027 UDP video probe")
    parser.add_argument("--bind", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=3334)
    parser.add_argument("--duration", type=float, default=30.0)
    parser.add_argument("--save-h265", type=Path, default=None)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    if args.self_test:
        return self_test()

    assembler = Assembler()
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 * 1024 * 1024)
    sock.bind((args.bind, args.port))
    sock.settimeout(0.25)

    if args.save_h265 is not None:
        args.save_h265.parent.mkdir(parents=True, exist_ok=True)
    output = args.save_h265.open("wb") if args.save_h265 is not None else None
    started = time.monotonic()
    next_report = started + 1.0
    last_packet = None
    first_payload = b""

    print(f"listening on {args.bind}:{args.port} for {args.duration:.1f}s")
    try:
        while time.monotonic() - started < args.duration:
            try:
                datagram, address = sock.recvfrom(65535)
            except socket.timeout:
                datagram = b""
                address = ("-", 0)
            if datagram:
                now = time.monotonic()
                last_packet = now
                complete = assembler.feed(datagram, now)
                if complete is not None:
                    if not first_payload:
                        first_payload = complete[:64]
                    if output is not None:
                        output.write(complete)

            now = time.monotonic()
            if now >= next_report:
                elapsed = max(1e-9, now - started)
                age = "never" if last_packet is None else f"{(now - last_packet) * 1000:.1f}ms"
                mbps = assembler.stats.payload_bytes * 8 / elapsed / 1_000_000
                print(
                    f"t={elapsed:5.1f}s pkts={assembler.stats.packets:7d} "
                    f"frames={assembler.stats.completed_frames:5d} "
                    f"timeouts={assembler.stats.timed_out_frames:4d} "
                    f"jumps={assembler.stats.frame_jumps:4d} "
                    f"malformed={assembler.stats.malformed:3d} "
                    f"{mbps:6.1f}Mbit/s last={age}"
                )
                assembler.expire(now)
                next_report += 1.0
    finally:
        sock.close()
        if output is not None:
            output.close()

    if first_payload:
        if first_payload.startswith(b"\x00\x00\x00\x01"):
            framing = "Annex-B 4-byte start code"
        elif first_payload.startswith(b"\x00\x00\x01"):
            framing = "Annex-B 3-byte start code"
        else:
            framing = "no Annex-B start code in first bytes; inspect length-prefixed framing"
        print(f"first frame: {framing}")
        print(f"first bytes: {first_payload[:32].hex()}")

    print("stats:", assembler.stats)
    if args.save_h265 is not None:
        print("saved:", args.save_h265.resolve())
    return 0 if assembler.stats.completed_frames > 0 else 2


if __name__ == "__main__":
    raise SystemExit(main())
