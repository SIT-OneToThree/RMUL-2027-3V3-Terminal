from __future__ import annotations

import argparse
import json
import re
import statistics
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_RUNTIME_ROOT = ROOT / "build" / "windows-ucrt64" / "tmp"


def latest_runtime_log() -> Path:
    candidates = sorted(
        DEFAULT_RUNTIME_ROOT.glob("runtime_*/runtime.log"),
        key=lambda path: path.stat().st_mtime,
        reverse=True,
    )
    if not candidates:
        raise RuntimeError(f"No runtime logs found under {DEFAULT_RUNTIME_ROOT}")
    return candidates[0]


def int_field(line: str, name: str) -> int | None:
    match = re.search(rf"\b{re.escape(name)}=(-?\d+)\b", line)
    return int(match.group(1)) if match else None


def summarize(path: Path) -> dict:
    summary_lines = []
    decode_lines = []
    render_lines = []
    stall_lines = []

    with path.open("r", encoding="utf-8", errors="replace") as stream:
        for line in stream:
            if "RM26_VIDEO_FRAME_SUMMARY" in line:
                summary_lines.append(line)
            elif "RM26_VIDEO_FRAME_TIMING" in line and "stage=decode" in line:
                decode_lines.append(line)
            elif "RM26_VIDEO_FRAME_TIMING" in line and "stage=render" in line:
                render_lines.append(line)
            elif "RM26_VIDEO_STALL" in line:
                stall_lines.append(line)

    decoded = [
        line for line in decode_lines if int_field(line, "decoded") == 1
    ]
    decode_ms = [
        value
        for line in decoded
        if (value := int_field(line, "decode_ms")) is not None
    ]
    frame_ids = [
        value
        for line in summary_lines
        if (value := int_field(line, "frame_id")) is not None
    ]
    payload_bytes = sum(
        value
        for line in summary_lines
        if (value := int_field(line, "total_bytes")) is not None
    )

    return {
        "runtime_log": str(path),
        "frames": len(summary_lines),
        "complete_frames": sum(
            int_field(line, "complete") == 1 for line in summary_lines
        ),
        "incomplete_frames": sum(
            int_field(line, "complete") == 0 for line in summary_lines
        ),
        "timeout_frames": sum(
            int_field(line, "timeout") == 1 for line in summary_lines
        ),
        "missing_slices": sum(
            value
            for line in summary_lines
            if (value := int_field(line, "missing_slice_count")) is not None
        ),
        "frame_gaps": sum(
            value
            for line in summary_lines
            if (value := int_field(line, "frame_gap_count")) is not None
        ),
        "payload_bytes": payload_bytes,
        "payload_mib": round(payload_bytes / 1024 / 1024, 3),
        "decoded_frames": len(decoded),
        "rendered_frames": len(render_lines),
        "stall_events": len(stall_lines),
        "decode_ms_median": (
            round(statistics.median(decode_ms), 3) if decode_ms else None
        ),
        "decode_ms_p95": (
            round(statistics.quantiles(decode_ms, n=20)[18], 3)
            if len(decode_ms) >= 20
            else (max(decode_ms) if decode_ms else None)
        ),
        "decode_ms_max": max(decode_ms) if decode_ms else None,
        "first_frame_id": min(frame_ids) if frame_ids else None,
        "last_frame_id": max(frame_ids) if frame_ids else None,
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Summarize the latest RM27 client video runtime log"
    )
    parser.add_argument("--log", type=Path, help="Runtime log path")
    parser.add_argument("--json", action="store_true", help="Print JSON only")
    args = parser.parse_args()

    path = args.log or latest_runtime_log()
    if not path.exists():
        raise SystemExit(f"Runtime log does not exist: {path}")

    result = summarize(path)
    if args.json:
        print(json.dumps(result, indent=2, ensure_ascii=False))
    else:
        print(f"runtime_log={result['runtime_log']}")
        print(
            f"frames={result['frames']} complete={result['complete_frames']} "
            f"incomplete={result['incomplete_frames']} "
            f"timeout={result['timeout_frames']}"
        )
        print(
            f"missing_slices={result['missing_slices']} "
            f"frame_gaps={result['frame_gaps']} "
            f"payload_mib={result['payload_mib']}"
        )
        print(
            f"decoded={result['decoded_frames']} "
            f"rendered={result['rendered_frames']} "
            f"stalls={result['stall_events']}"
        )
        print(
            f"decode_ms median={result['decode_ms_median']} "
            f"p95={result['decode_ms_p95']} max={result['decode_ms_max']}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
