import json, math, random, ssl, time
import paho.mqtt.client as mqtt
M = json.load(open("/ml/model.json"))
def classify(v, i):
    h = [math.tanh(v/12*M["W1"][0][j] + i*4*M["W1"][1][j] + M["b1"][j]) for j in range(8)]
    o = [M["b2"][k] + sum(h[j]*M["W2"][j][k] for j in range(8)) for k in range(3)]
    return o.index(max(o))
ch = [dict(on=1, why="", wh=0.0, amps=.18, ml=0) for _ in range(2)]
def cmd(c, u, m):
    s = m.payload.decode(); x = ch[0 if s[:1] == "1" else 1]; a = s[1:]
    if a == "on": x.update(on=1, why="", ml=0)
    elif a == "off": x.update(on=0, why="manual")
    elif a in ("stall", "normal"): x["amps"] = .45 if a == "stall" else .18
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
c.tls_set("/certs/ca.crt", "/certs/sim.crt", "/certs/sim.key", cert_reqs=ssl.CERT_REQUIRED)
c.on_connect = lambda c, *a: c.subscribe("energy/cmd")
c.on_message = cmd
c.connect("broker", 8883); c.loop_start()
while True:
    out = []
    for x in ch:
        v = 12.0 if x["on"] else 0.0
        i = x["amps"] + random.uniform(-.005, .005) if x["on"] else 0.0
        if x["on"]:
            x["ml"] = classify(v, i)
            if v*i > 4: x.update(on=0, why="over")
        x["wh"] += v*i/3600
        out.append(dict(v=v, i=i, p=v*i, wh=x["wh"], on=x["on"], why=x["why"], ml=x["ml"]))
    if ch[0]["on"] and ch[1]["on"] and out[0]["p"] + out[1]["p"] > 6: ch[1].update(on=0, why="budget")
    c.publish("energy/data", json.dumps({"ch": out})); time.sleep(1)
