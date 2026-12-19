import os
import paho.mqtt.client as mqtt

HOST = os.environ["EMQX_HOST"]
USER = os.environ["EMQX_USER"]
PASS = os.environ["EMQX_PASS"]
PORT = 8883
FILTER = "vehicle/test/#"      # change this in the wildcard test

def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code.is_failure:
        print("connect failed:", reason_code)
        return
    print("connected")
    client.subscribe(FILTER, qos=1)

def on_subscribe(client, userdata, mid, reason_code_list, properties):
    print("SUBACK:", [(r.value, str(r)) for r in reason_code_list])

def on_message(client, userdata, msg):
    tag = " [retained]" if msg.retain else ""
    print(f"{msg.topic} (qos{msg.qos}){tag}: {msg.payload.decode(errors='replace')}")

client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="py-subscriber",
                     protocol=mqtt.MQTTv5)
client.username_pw_set(USER, PASS)
client.tls_set(ca_certs="emqx-ca.crt")
client.on_connect = on_connect
client.on_subscribe = on_subscribe
client.on_message = on_message
client.connect(HOST, PORT, keepalive=30)
client.loop_forever()