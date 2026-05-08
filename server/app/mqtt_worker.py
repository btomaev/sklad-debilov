import os
import json
import paho.mqtt.client as mqtt
from .database import SessionLocal, engine
from .models import SensorData
from sqlalchemy import text

MQTT_BROKER = os.getenv("MQTT_BROKER", "localhost")
MQTT_PORT = int(os.getenv("MQTT_PORT", 1883))
MQTT_TOPIC = "aqmon/sensors/data"

def init_db_timescale():
    with engine.connect() as conn:
        conn.execute(text("CREATE EXTENSION IF NOT EXISTS timescaledb CASCADE;"))
        try:
            conn.execute(text("SELECT create_hypertable('sensor_data', 'time', if_not_exists => TRUE);"))
            conn.commit()
        except Exception as e:
            print("TimescaleDB hypertable setup skipped or already exists:", e)

def on_connect(client, userdata, flags, rc):
    print(f"Connected to MQTT Broker with result code {rc}")
    client.subscribe(MQTT_TOPIC)

def on_message(client, userdata, msg):
    try:
        payload = json.loads(msg.payload.decode('utf-8'))
        db = SessionLocal()
        db_record = SensorData(
            node_id=payload.get("node_id"),
            co2=payload.get("co2"),
            temperature=payload.get("temp"),
            humidity=payload.get("hum"),
            voc=payload.get("voc")
        )
        db.add(db_record)
        db.commit()
        db.close()
    except Exception as e:
        print(f"Error saving MQTT message: {e}")

def start_mqtt_worker():
    init_db_timescale()
    client = mqtt.Client()
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(MQTT_BROKER, MQTT_PORT, 60)
    client.loop_start()