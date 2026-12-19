import os, time
import paho.mqtt.client as mqtt

found = {}

def on_connect(c, u, flags, rc, props):
    if rc.is_failure:
        print("connect failed:", rc)
        return
    c.subscribe("vehicle/#", qos=1)

def on_message(c, u, msg):
    if msg.retain and msg.payload:          # retained deliveries only
        found[msg.topic] = msg.payload.decode(errors="replace")

c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="py-clear-all",
                protocol=mqtt.MQTTv5)
c.username_pw_set(os.environ["EMQX_USER"], os.environ["EMQX_PASS"])
c.tls_set(ca_certs="emqx-ca.crt")
c.on_connect = on_connect
c.on_message = on_message
c.connect(os.environ["EMQX_HOST"], 8883, keepalive=30)
c.loop_start()
time.sleep(4)                               # retained messages arrive right after SUBACK

if not found:
    print("no retained messages under vehicle/#")
for topic, payload in found.items():
    print("clearing", topic, "(was:", payload + ")")
    c.publish(topic, b"", qos=1, retain=True).wait_for_publish()
c.disconnect()
c.loop_stop()
