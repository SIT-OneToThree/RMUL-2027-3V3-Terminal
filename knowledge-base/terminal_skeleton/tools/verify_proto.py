from __future__ import annotations

import json
from pathlib import Path

import robomaster_2027_pb2 as rm


def main() -> int:
    project = Path(__file__).resolve().parents[1]
    golden_path = project / "tests" / "golden" / "2027_game_status.json"
    golden = json.loads(golden_path.read_text(encoding="utf-8"))

    message_types = rm.DESCRIPTOR.message_types_by_name
    if len(message_types) != 33:
        raise AssertionError(f"expected 33 messages, got {len(message_types)}")

    wire = bytes.fromhex(golden["wire_hex"])
    parsed = rm.GameStatus.FromString(wire)
    for field, expected in golden["fields"].items():
        actual = getattr(parsed, field)
        if actual != expected:
            raise AssertionError(f"{field}: expected {expected!r}, got {actual!r}")

    reserialized = parsed.SerializeToString(deterministic=True)
    if reserialized != wire:
        raise AssertionError(
            f"wire mismatch: expected {wire.hex()}, got {reserialized.hex()}"
        )

    print(f"proto verified: {len(message_types)} messages")
    print(f"GameStatus golden verified: {wire.hex()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
