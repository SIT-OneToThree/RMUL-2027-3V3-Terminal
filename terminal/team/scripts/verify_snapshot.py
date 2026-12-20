from __future__ import annotations

import argparse
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path
from urllib.request import Request, urlopen


REPO = "Yang9008-max/27RM_Terminal"
COMMIT = "9c7aca8e64e97fc9b9f32b5a96fb63ff058af3b1"
BASELINE_COMMIT = "2ff9aa0"
ROOT = Path(__file__).resolve().parents[2]
LOCAL_METADATA_PATHS = {"UPSTREAM_SNAPSHOT.json"}


def git_blob_sha1(path: Path) -> str:
    data = path.read_bytes()
    return git_blob_sha1_bytes(data)


def git_blob_sha1_bytes(data: bytes) -> str:
    header = f"blob {len(data)}\0".encode()
    return hashlib.sha1(header + data).hexdigest()


def load_overrides() -> dict[str, dict]:
    overrides_path = ROOT / "team" / "upstream-overrides.json"
    payload = json.loads(overrides_path.read_text(encoding="utf-8"))
    return {item["path"]: item for item in payload["overrides"]}


def local_entries() -> list[dict]:
    result = subprocess.run(
        ["git", "-C", str(ROOT), "ls-tree", "-r", "-z", BASELINE_COMMIT],
        check=False,
        capture_output=True,
    )
    if result.returncode != 0:
        error = result.stderr.decode(errors="replace").strip()
        raise RuntimeError(
            f"cannot read local baseline {BASELINE_COMMIT}: {error}. "
            "Use --remote after confirming network access."
        )

    entries = []
    for record in result.stdout.split(b"\0"):
        if not record:
            continue
        metadata, raw_path = record.split(b"\t", 1)
        _, object_type, sha = metadata.decode("ascii").split()
        path = os.fsdecode(raw_path)
        if object_type == "blob" and path not in LOCAL_METADATA_PATHS:
            entries.append({"path": path, "sha": sha})
    return entries


def remote_entries(timeout: int) -> list[dict]:
    url = f"https://api.github.com/repos/{REPO}/git/trees/{COMMIT}?recursive=1"
    with urlopen(
        Request(url, headers={"User-Agent": "Codex"}),
        timeout=timeout,
    ) as response:
        payload = json.load(response)
    if payload.get("truncated"):
        raise RuntimeError("GitHub tree response was truncated")
    return [
        item
        for item in payload["tree"]
        if item["type"] == "blob" and not item["path"].startswith("resources/")
    ]


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify the pinned upstream snapshot")
    parser.add_argument(
        "--remote",
        action="store_true",
        help="Compare against GitHub instead of the pinned local Git baseline",
    )
    parser.add_argument("--timeout", type=int, default=60)
    args = parser.parse_args()

    entries = remote_entries(args.timeout) if args.remote else local_entries()
    overrides = load_overrides()
    if not args.remote:
        entry_paths = {item["path"] for item in entries}
        entries.extend(
            {"path": path, "sha": None}
            for path in overrides
            if path not in entry_paths
        )
    mode = "remote" if args.remote else f"offline-baseline-{BASELINE_COMMIT}"

    checked = 0
    total_bytes = 0
    missing = []
    mismatched = []
    approved_overrides = []
    for item in entries:
        if item["path"].startswith("resources/"):
            continue
        path = ROOT / item["path"]
        if not path.exists():
            missing.append(item["path"])
            continue
        total_bytes += path.stat().st_size
        actual_sha = git_blob_sha1(path)
        if actual_sha != item["sha"]:
            override = overrides.get(item["path"])
            if (
                override is not None
                and actual_sha == override["expected_git_blob_sha1"]
            ):
                approved_overrides.append(item["path"])
            else:
                mismatched.append(item["path"])
        checked += 1

    print(
        f"mode={mode} checked={checked} bytes={total_bytes} "
        f"missing={len(missing)} mismatched={len(mismatched)} "
        f"approved_overrides={len(approved_overrides)}"
    )
    for path in approved_overrides:
        print(f"APPROVED_OVERRIDE {path}")
    for path in missing[:20]:
        print(f"MISSING {path}", file=sys.stderr)
    for path in mismatched[:20]:
        print(f"MISMATCH {path}", file=sys.stderr)
    return 0 if not missing and not mismatched else 1


if __name__ == "__main__":
    raise SystemExit(main())
