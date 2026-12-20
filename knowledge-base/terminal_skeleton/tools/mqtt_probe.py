from __future__ import annotations

import argparse
import json
import sys
import time
from pathlib import Path

from google.protobuf.json_format import MessageToDict

try:
    import paho.mqtt.client as mqtt
except ImportError as error:
    raise SystemExit("Install paho-mqtt first: python -m pip install paho-mqtt") from error


DEFAULT_TOPICS = (
    "GameStatus",
    "GlobalUnitStatus",
    "GlobalLogisticsStatus",
    "GlobalSpecialMechanism",
    "Event",
    "RobotInjuryStat",
    "RobotRespawnStatus",
    "RobotStaticStatus",
    "RobotDynamicStatus",
    "RobotModuleStatus",
    "RobotPosition",
    "Buff",
    "PenaltyInfo",
    "RobotPathPlanInfo",
    "MapClickInfo",
    "RadarInfoToClient",
    "CustomByteBlock",
    "TechCoreMotionStateSync",
    "RobotPerformanceSelectionSync",
    "RuneStatusSync",
    "SentryStatusSync",
    "DartSelectTargetStatusSync",
    "SentryCtrlResult",
)


def load_schema():
    project = Path(__file__).resolve().parents[1]
    generated = project / "build" / "proto-verify" / "python"
    if not generated.exists():
        raise SystemExit(
            "Generated schema not found. Run tools\\verify_proto.ps1 first."
        )
    sys.path.insert(0, str(generated))
    import robomaster_2027_pb2 as rm

    return rm


def main() -> int:
    parser = argparse.ArgumentParser(description="Official 2027 MQTT probe")
    parser.add_argument("--host", default="192.168.12.1")
    parser.add_argument("--port", type=int, default=3333)
    parser.add_argument("--client-id", required=True)
    parser.add_argument("--topic", action="append", dest="topics")
    parser.add_argument("--duration", type=float, default=0.0)
    parser.add_argument("--raw", action="store_true")
    args = parser.parse_args()

    rm = load_schema()
    topics = tuple(args.topics) if args.topics else DEFAULT_TOPICS
    started = time.monotonic()

    def on_connect(client, userdata, flags, reason_code, properties):
        print(f"connected: {reason_code}")
        for topic in topics:
            result, _ = client.subscribe(topic, qos=1)
            print(f"subscribe {topic}: {result}")

    def on_message(client, userdata, message):
        topic = message.topic
        payload = message.payload
        prefix = f"{len(payload)} bytes"
        if args.raw:
            prefix += f" hex={payload[:64].hex()}"
        print(f"\n[{topic}] {prefix}")
        message_type = getattr(rm, topic, None)
        if message_type is None:
            print("  no top-level protobuf type")
            return
        try:
            parsed = message_type.FromString(payload)
            data = MessageToDict(
                parsed,
                preserving_proto_field_name=True,
                use_integers_for_enums=False,
            )
            print(json.dumps(data, ensure_ascii=False, indent=2))
        except Exception as error:
            print(f"  decode failed: {error}")

    def on_disconnect(client, userdata, flags, reason_code, properties):
        print(f"disconnected: {reason_code}")

    client = mqtt.Client(
        callback_api_version=mqtt.CallbackAPIVersion.VERSION2,
        client_id=args.client_id,
    )
    client.on_connect = on_connect
    client.on_message = on_message
    client.on_disconnect = on_disconnect
    client.reconnect_delay_set(min_delay=1, max_delay=5)

    try:
        client.connect(args.host, args.port, keepalive=10)
    except Exception as error:
        raise SystemExit(f"connect failed: {error}") from error

    if args.duration > 0:
        client.loop_start()
        try:
            while time.monotonic() - started < args.duration:
                time.sleep(0.1)
        finally:
            client.disconnect()
            client.loop_stop()
    else:
        client.loop_forever()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
