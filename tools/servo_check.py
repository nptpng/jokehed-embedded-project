"""Servo / dial check: moves the needle to Outside, then Study, then back, with a countdown.

Use:  python tools/servo_check.py
Sends the same commands as Telegram /gym and /class to the laptop broker (login from laptop/.env, never printed).
"""
import json, os, sys, time
import paho.mqtt.client as mqtt

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
env = {}
for line in open(os.path.join(REPO, "laptop", ".env"), encoding="utf-8"):
    line = line.strip()
    if "=" in line and not line.startswith("#"):
        k, v = line.split("=", 1); env[k.strip()] = v.strip().strip('"')
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="servo-check-%d" % (time.time() % 10000))
if env.get("MQTT_USER"):
    c.username_pw_set(env["MQTT_USER"], env.get("MQTT_PASSWORD", ""))
c.connect("127.0.0.1", int(env.get("MQTT_PORT", "1883")), 30)
c.loop_start()

def send(activity, on):
    body = {"v": 1, "node_id": "bot1", "boot_id": "servo-check", "seq": int(time.time()), "ts": int(time.time()),
            "cmd": "activity", "activity": activity, "on": on}
    c.publish("daydial/gw/cmd", json.dumps(body), qos=1).wait_for_publish(10)

def hold(text, seconds):
    for s in range(seconds, 0, -1):
        print("\r%s  (%2d s) " % (text, s), end="", flush=True); time.sleep(1)
    print()

hold("LOOK AT THE NEEDLE NOW. It should be on the current activity. Test starts in", 8)
send("gym", True);   hold(">>> Needle must point at OUTSIDE", 10)
send("class", True); hold(">>> Needle must point at STUDY / WORK", 10)
send("class", False); send("gym", False)
hold(">>> Needle must go BACK to the current activity", 6)
c.loop_stop(); c.disconnect()
print("Servo check done.")
