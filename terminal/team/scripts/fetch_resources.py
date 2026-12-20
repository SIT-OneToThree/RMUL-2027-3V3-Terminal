from __future__ import annotations

import argparse
import hashlib
import json
import sys
import time
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
from urllib.parse import quote
from urllib.request import Request, urlopen


REPO = "Yang9008-max/27RM_Terminal"
COMMIT = "9c7aca8e64e97fc9b9f32b5a96fb63ff058af3b1"
ROOT = Path(__file__).resolve().parents[2]
HASH_CACHE = ROOT / ".deps" / "resources-qrc-sha256.json"


def fetch_tree() -> list[dict]:
    url = f"https://api.github.com/repos/{REPO}/git/trees/{COMMIT}?recursive=1"
    with urlopen(Request(url, headers={"User-Agent": "Codex"}), timeout=120) as response:
        payload = json.load(response)
    if payload.get("truncated"):
        raise RuntimeError("GitHub tree response was truncated")
    return [item for item in payload["tree"] if item["type"] == "blob"]


def qrc_paths() -> set[str]:
    qrc = ROOT / "resources.qrc"
    root = ET.parse(qrc).getroot()
    paths = set()
    for node in root.findall(".//file"):
        value = (node.text or "").strip()
        if value:
            paths.add(value.replace("\\", "/"))
    return paths


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def git_blob_sha1(data: bytes) -> str:
    header = f"blob {len(data)}\0".encode()
    return hashlib.sha1(header + data).hexdigest()


def load_hash_cache() -> dict[str, str]:
    if not HASH_CACHE.exists():
        return {}
    try:
        payload = json.loads(HASH_CACHE.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    return payload if isinstance(payload, dict) else {}


def save_hash_cache(cache: dict[str, str]) -> None:
    HASH_CACHE.parent.mkdir(parents=True, exist_ok=True)
    HASH_CACHE.write_text(
        json.dumps(cache, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )


def is_current(item: dict, hash_cache: dict[str, str]) -> bool:
    target = ROOT / item["path"]
    if not target.exists():
        return False

    expected_size = item.get("size")
    if expected_size is not None and target.stat().st_size != expected_size:
        return False

    expected_sha = item.get("sha")
    if expected_sha is not None:
        return git_blob_sha1(target.read_bytes()) == expected_sha

    # QRC-only mode has no remote metadata. A successful prior download is
    # recorded locally so placeholder or manually copied files are fetched.
    return hash_cache.get(item["path"]) == sha256_file(target)


def download(item: dict) -> tuple[str, str]:
    relative = item["path"]
    target = ROOT / relative
    expected_size = item.get("size")

    url = f"https://raw.githubusercontent.com/{REPO}/{COMMIT}/{quote(relative)}"
    for attempt in range(4):
        try:
            with urlopen(Request(url, headers={"User-Agent": "Codex"}), timeout=120) as response:
                data = response.read()
            if expected_size is not None and len(data) != expected_size:
                raise IOError(
                    f"{relative}: expected {expected_size} bytes, got {len(data)}"
                )
            expected_sha = item.get("sha")
            if expected_sha is not None and git_blob_sha1(data) != expected_sha:
                raise IOError(f"{relative}: Git blob SHA-1 mismatch")
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
            return relative, hashlib.sha256(data).hexdigest()
        except Exception:
            if attempt == 3:
                raise
            time.sleep(1 + attempt)
    raise RuntimeError(f"{relative}: download failed")


def main() -> int:
    parser = argparse.ArgumentParser(description="Fetch upstream RM27 resource assets")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument(
        "--all",
        action="store_true",
        help="Fetch every upstream resource instead of only resources.qrc references",
    )
    parser.add_argument("--workers", type=int, default=8)
    args = parser.parse_args()

    qrc = qrc_paths()
    hash_cache = load_hash_cache()
    if args.all:
        tree = fetch_tree()
        all_files = [
            item for item in tree if item["path"].startswith("resources/")
        ]
        files = all_files
        missing_from_tree = qrc - {item["path"] for item in all_files}
        if missing_from_tree:
            raise RuntimeError(
                f"qrc paths missing from upstream tree: {sorted(missing_from_tree)[:10]}"
            )
        total_bytes = sum(item["size"] for item in files)
    else:
        files = [{"path": path, "size": None} for path in sorted(qrc)]
        total_bytes = None
    missing = [item for item in files if not is_current(item, hash_cache)]
    absent = sum(not (ROOT / item["path"]).exists() for item in missing)
    untrusted = len(missing) - absent
    if total_bytes is None:
        print(
            f"mode=qrc files={len(files)} size=unknown "
            f"qrc_refs={len(qrc)} absent={absent} untrusted={untrusted}"
        )
    else:
        missing_bytes = sum(item["size"] for item in missing)
        print(
            f"mode=all files={len(files)} mib={total_bytes / 1024 / 1024:.2f} "
            f"qrc_refs={len(qrc)} absent={absent} untrusted={untrusted} "
            f"missing_mib={missing_bytes / 1024 / 1024:.2f}"
        )
    if args.dry_run:
        return 0

    errors = []
    completed = 0
    with ThreadPoolExecutor(max_workers=max(1, args.workers)) as pool:
        futures = {pool.submit(download, item): item["path"] for item in missing}
        for future in as_completed(futures):
            path = futures[future]
            try:
                _, digest = future.result()
                hash_cache[path] = digest
                completed += 1
                if completed % 20 == 0 or completed == len(missing):
                    print(f"completed {completed}/{len(missing)}")
            except Exception as error:
                errors.append((path, str(error)))

    if completed:
        save_hash_cache(hash_cache)

    if errors:
        for path, error in errors[:20]:
            print(f"ERROR {path}: {error}", file=sys.stderr)
        return 1
    print("resources complete")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
