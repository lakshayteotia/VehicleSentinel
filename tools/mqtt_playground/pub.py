import os, sys, time, json, random
import paho.mqtt.client as mqtt

HOST = os.environ["EMQX_HOST"]
USER = os.environ["EMQX_USER"]
PASS = os.environ["EMQX_PASS"]
PORT = 8883
STATUS = "vehicle/test/status"
TELEMETRY = "vehicle/test/telemetry"
CLEAN_EXIT = len(sys.argv) > 1 and sys.argv[1] == "clean"

def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code.is_failure:
        print("connect failed:", reason_code)
        return
    print("connected")
    client.publish(STATUS, "ONLINE", qos=1, retain=True)

def on_publish(client, userdata, mid, reason_code, properties):
    if reason_code.is_failure:
        print("PUBLISH REFUSED:", reason_code)

client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="py-publisher",
                     protocol=mqtt.MQTTv5)
client.username_pw_set(USER, PASS)
client.tls_set(ca_certs="emqx-ca.crt")
client.will_set(STATUS, "OFFLINE", qos=1, retain=True)    # Last Will
client.on_connect = on_connect
client.on_publish = on_publish
client.connect(HOST, PORT, keepalive=30)
client.loop_start()

try:
    seq = 0
    while True:
        payload = json.dumps({"seq": seq,
                              "temp": round(20 + random.uniform(0, 10), 2),
                              "hum": round(50 + random.uniform(0, 20), 1)})
        client.publish(TELEMETRY, payload, qos=0)
        print("published", payload)
        seq += 1
        time.sleep(2)
except KeyboardInterrupt:
    if CLEAN_EXIT:
        client.publish(STATUS, "OFFLINE", qos=1, retain=True).wait_for_publish()
        client.disconnect()
        client.loop_stop()
        print("clean exit")
    else:
        print("exiting without disconnect: the broker should publish the Last Will")
        os._exit(0)