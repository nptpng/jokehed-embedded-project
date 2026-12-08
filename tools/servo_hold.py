"""Put the needle on one known position and leave it there (to fit the needle on the servo shaft).

Use:  python tools/servo_hold.py study      needle must point at STUDY / WORK
      python tools/servo_hold.py outside    needle must point at OUTSIDE
      python tools/servo_hold.py off        back to the automatic activity
"""
import json, os, sys, time
import paho.mqtt.client as mqtt

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
want = (sys.argv[1] if len(sys.argv) > 1 else "study").lower()
env = {}
for line in open(os.path.join(REPO, "laptop", ".env"), encoding="utf-8"):
    line = line.strip()
    if "=" in line and not line.startswith("#"):
        k, v = line.split("=", 1); env[k.strip()] = v.strip().strip('"')
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="servo-hold-%d" % (time.time() % 10000))
if env.get("MQTT_USER"):
    c.username_pw_set(env["MQTT_USER"], env.get("MQTT_PASSWORD", ""))
c.connect("127.0.0.1", int(env.get("MQTT_PORT", "1883")), 30)
c.loop_start()
n = [int(time.time() * 10)]
def send(activity, on):
    n[0] += 1
    body = {"v": 1, "node_id": "bot1", "boot_id": "servo-hold", "seq": n[0], "ts": int(time.time()),
            "cmd": "activity", "activity": activity, "on": on}
    c.publish("daydial/gw/cmd", json.dumps(body), qos=1).wait_for_publish(10)
if want == "study":
    send("gym", False); send("class", True);  print("Needle position = STUDY / WORK (stays until 'off')")
elif want == "outside":
    send("class", False); send("gym", True);  print("Needle position = OUTSIDE (stays until 'off')")
else:
    send("gym", False); send("class", False); print("Manual position off: needle follows the activity again")
time.sleep(0.5); c.loop_stop(); c.disconnect()
