"""Show all DayDial MQTT messages (replaces `mosquitto_sub -t "daydial/#" -v`).

Usage:  python watch.py [topic] [host]      default: daydial/#  127.0.0.1
Password: from MQTT_PASSWORD in laptop/.env if it is set,
else you type it (hidden). The password is never printed.
"""
import getpass
import os
import sys
import time
from pathlib import Path

import paho.mqtt.client as mqtt

topic = sys.argv[1] if len(sys.argv) > 1 else "daydial/#"
host = sys.argv[2] if len(sys.argv) > 2 else "127.0.0.1"

env = Path(__file__).resolve().parent.parent / ".env"
try:
    from dotenv import load_dotenv
    load_dotenv(env)
except ImportError:
    pass
user = os.getenv("MQTT_USER") or "daydial"
password = os.getenv("MQTT_PASSWORD") or getpass.getpass(f"Broker password for '{user}': ")


def on_connect(client, userdata, flags, rc, props=None):
    if rc == 0:
        print(f"[connected to {host}:1883 as {user}] subscribe {topic}")
        client.subscribe(topic, qos=1)
    else:
        print(f"[connect refused: {rc}] wrong user/password?")


def on_message(client, userdata, msg):
    flag = " (retained)" if msg.retain else ""
    print(f"{time.strftime('%H:%M:%S')} {msg.topic}{flag} {msg.payload.decode(errors='replace')}")


c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=f"watch-{os.getpid()}")
c.username_pw_set(user, password)
c.on_connect = on_connect
c.on_message = on_message
c.connect(host, 1883, keepalive=30)
try:
    c.loop_forever()
except KeyboardInterrupt:
    pass
