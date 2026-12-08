"""Servo wiring helper: makes gw1 move the needle every 4 s (Outside <-> current group) for N seconds.

Use:  python tools/servo_loop.py [seconds]     (default 90)
Run it, then check / wiggle the 3 servo wires. The needle jumps as soon as the wiring is right.
"""
import json, os, sys, time
import paho.mqtt.client as mqtt

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
total = int(sys.argv[1]) if len(sys.argv) > 1 else 90
env = {}
for line in open(os.path.join(REPO, "laptop", ".env"), encoding="utf-8"):
    line = line.strip()
    if "=" in line and not line.startswith("#"):
        k, v = line.split("=", 1); env[k.strip()] = v.strip().strip('"')
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="servo-loop-%d" % (time.time() % 10000))
if env.get("MQTT_USER"):
    c.username_pw_set(env["MQTT_USER"], env.get("MQTT_PASSWORD", ""))
c.connect("127.0.0.1", int(env.get("MQTT_PORT", "1883")), 30)
c.loop_start()

def send(activity, on):
    body = {"v": 1, "node_id": "bot1", "boot_id": "servo-loop", "seq": int(time.time() * 10), "ts": int(time.time()),
            "cmd": "activity", "activity": activity, "on": on}
    c.publish("daydial/gw/cmd", json.dumps(body), qos=1).wait_for_publish(10)

end = time.time() + total
i = 0
try:
    while time.time() < end:
        i += 1
        act = "gym" if i % 2 else "class"          # Outside <-> Study: a 90 degree move each time
        send(act, True)
        print("%s  move %2d -> %s   (%d s left)" % (time.strftime("%H:%M:%S"), i,
              "OUTSIDE" if act == "gym" else "STUDY", int(end - time.time())), flush=True)
        time.sleep(4)
finally:
    send("gym", False); send("class", False)
    time.sleep(0.5); c.loop_stop(); c.disconnect()
    print("Loop ended. Needle goes back to the current activity.")
