# /// script
# requires-python = ">=3.10"
# dependencies = ["paho-mqtt>=2.0"]
# ///
"""Fake rules controller to test the meeple firmware (docs/protocol.md).

    uv run tools/fake_controller.py            # from the ESP-01 folder

It starts Mosquitto if nothing is listening on port 1883, checks that
MQTT_HOST in include/secrets.h is one of this PC's IPs, prints every message
the meeples send and lets you send LED patterns and controller status.
Type `help` once it is running.
"""

import argparse
import json
import re
import shutil
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

import paho.mqtt.client as mqtt

HERE = Path(__file__).resolve().parent
SECRETS = HERE.parent / "include" / "secrets.h"
BROKER_CONF = HERE / "mosquitto.conf"

PATTERNS = ["off", "idle", "active", "error", "danger", "dead", "winner"]
QOS = 2

# The meeple ignores LED messages with a lower rev than the last one it
# applied, and it remembers it until it reboots. Starting from the current
# time keeps rev growing even if this script is restarted.
rev = int(time.time())

print_lock = threading.Lock()


def say(tag: str, text: str, color: str = "0") -> None:
    with print_lock:
        stamp = time.strftime("%H:%M:%S")
        print(f"\r\033[{color}m{stamp} {tag:<10} {text}\033[0m")


# ---------------------------------------------------------------------------
# Environment checks
# ---------------------------------------------------------------------------
def local_ips() -> list[str]:
    try:
        out = subprocess.run(["ip", "-4", "-o", "addr"], capture_output=True,
                             text=True).stdout
        return re.findall(r"inet (\d+\.\d+\.\d+\.\d+)", out)
    except FileNotFoundError:
        return []


def check_secrets() -> None:
    if not SECRETS.exists():
        say("check", "include/secrets.h not found", "33")
        return
    text = SECRETS.read_text()
    host = re.search(r"MQTT_HOST\s+IPAddress\(([\d\s,]+)\)", text)
    ssid = re.search(r'WIFI_SSID\s+"([^"]*)"', text)
    ips = local_ips()
    if ssid:
        say("check", f"meeple Wi-Fi: {ssid.group(1)!r}")
    if host:
        ip = ".".join(p.strip() for p in host.group(1).split(","))
        if ip in ips:
            say("check", f"MQTT_HOST {ip} is this PC: OK", "32")
        else:
            say("check", f"MQTT_HOST {ip} is NOT this PC (PC IPs: "
                f"{', '.join(ips)}). Fix secrets.h and reflash.", "31")


def port_open(host: str, port: int) -> bool:
    with socket.socket() as s:
        s.settimeout(0.5)
        return s.connect_ex((host, port)) == 0


def start_broker() -> subprocess.Popen | None:
    if port_open("127.0.0.1", 1883):
        say("broker", "already running on port 1883, using it "
            "(meeple connections will not be shown)")
        return None
    if not shutil.which("mosquitto"):
        sys.exit("mosquitto is not installed and no broker is running")

    proc = subprocess.Popen(["mosquitto", "-v", "-c", str(BROKER_CONF)],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True)

    def follow() -> None:
        # Only show what helps to debug the meeple connections (lms-m1...).
        for line in proc.stdout:
            line = line.strip()
            is_meeple = "lms-m" in line
            m = re.search(r"New client connected from ([\d.]+):\d+ as (\S+)", line)
            if m and is_meeple:
                say("broker", f"{m.group(2)} connected from {m.group(1)}", "32")
            elif is_meeple and ("disconnect" in line.lower() or "closed" in line):
                say("broker", line.split(": ", 1)[-1], "33")
            elif "Error" in line:
                say("broker", line.split(": ", 1)[-1], "31")

    threading.Thread(target=follow, daemon=True).start()
    for _ in range(20):
        if port_open("127.0.0.1", 1883):
            say("broker", "mosquitto started on port 1883", "32")
            return proc
        time.sleep(0.1)
    sys.exit("mosquitto did not start")


# ---------------------------------------------------------------------------
# MQTT
# ---------------------------------------------------------------------------
def on_connect(client, _userdata, _flags, reason, _props):
    if reason.is_failure:
        say("mqtt", f"connection failed: {reason}", "31")
        return
    client.subscribe("lms/meeple/+/#", qos=QOS)
    set_controller(client, True)


def on_message(_client, _userdata, msg):
    # lms/meeple/m1/tag -> ("m1", "tag")
    parts = msg.topic.split("/")
    if len(parts) != 4:
        return
    meeple, kind = parts[2], parts[3]
    if kind == "led":
        return  # our own messages
    text = msg.payload.decode(errors="replace") or "(retained cleared)"
    color = {"status": "36", "tag": "35", "log": "90"}.get(kind, "0")
    if kind == "status" and msg.retain:
        text += "  [retained]"
    say(f"{meeple}/{kind}", text, color)


def set_controller(client, online: bool) -> None:
    client.publish("lms/controller/status", json.dumps({"online": online}),
                   qos=QOS, retain=True)
    say("sent", f"controller {'online' if online else 'offline'}", "34")


def send_led(client, meeple: str, pattern: str, old: bool = False) -> None:
    global rev
    if old:
        payload = {"rev": rev - 100, "pattern": pattern}
    else:
        rev += 1
        payload = {"rev": rev, "pattern": pattern}
    client.publish(f"lms/meeple/{meeple}/led", json.dumps(payload), qos=QOS,
                   retain=True)
    say("sent", f"{meeple}/led {payload}", "34")


def demo(client, meeple: str, seconds: float) -> None:
    for pattern in ["active", "idle", "error", "danger", "winner", "off"]:
        send_led(client, meeple, pattern)
        time.sleep(seconds if pattern != "winner" else 7)
    say("demo", "done")


def clear_retained(client, meeple: str) -> None:
    for topic in (f"lms/meeple/{meeple}/led", f"lms/meeple/{meeple}/status",
                  "lms/controller/status"):
        client.publish(topic, None, qos=QOS, retain=True)
    say("sent", f"retained messages of {meeple} and controller cleared", "34")


HELP = """\
  led <pattern>    send an LED pattern ({patterns})
  old <pattern>    send a pattern with an old rev (the meeple must ignore it)
  demo             go through every pattern, 4 s each
  online/offline   controller status (the meeple blinks fast while offline)
  meeple <id>      change the target meeple (now: {meeple})
  clear            delete the retained test messages
  quit             exit (publishes controller offline)"""


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--meeple", default="m1")
    parser.add_argument("--host", default="127.0.0.1",
                        help="broker address (default: this PC)")
    args = parser.parse_args()
    meeple = args.meeple

    check_secrets()
    broker = start_broker() if args.host == "127.0.0.1" else None

    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2,
                         client_id="lms-controller")
    client.will_set("lms/controller/status", json.dumps({"online": False}),
                    qos=QOS, retain=True)
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(args.host, 1883, keepalive=10)
    client.loop_start()

    say("ready", f"target meeple: {meeple}. Type 'help' for the commands.")
    try:
        while True:
            line = input().strip().split()
            if not line:
                continue
            cmd, arg = line[0], (line[1] if len(line) > 1 else "")
            if cmd in ("led", "old") and arg in PATTERNS:
                send_led(client, meeple, arg, old=(cmd == "old"))
            elif cmd == "demo":
                threading.Thread(target=demo, args=(client, meeple, 4),
                                 daemon=True).start()
            elif cmd in ("online", "offline"):
                set_controller(client, cmd == "online")
            elif cmd == "meeple" and arg:
                meeple = arg
                say("ready", f"target meeple: {meeple}")
            elif cmd == "clear":
                clear_retained(client, meeple)
            elif cmd in ("quit", "exit", "q"):
                break
            else:
                print(HELP.format(patterns=", ".join(PATTERNS), meeple=meeple))
    except (KeyboardInterrupt, EOFError):
        pass
    finally:
        set_controller(client, False)
        time.sleep(0.3)
        client.loop_stop()
        client.disconnect()
        if broker:
            broker.terminate()


if __name__ == "__main__":
    main()
