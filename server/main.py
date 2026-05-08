import os
import json
import time
import paho.mqtt.client as mqtt
import psycopg2
from psycopg2 import sql


# --- Environment Variables ---
MQTT_BROKER = os.getenv("MQTT_BROKER", "localhost")
MQTT_PORT = int(os.getenv("MQTT_PORT", 1883))
MQTT_TOPIC = os.getenv("MQTT_TOPIC", "aqmon/data")

DB_HOST = os.getenv("DB_HOST", "localhost")
DB_NAME = os.getenv("DB_NAME", "aqmon_db")
DB_USER = os.getenv("DB_USER", "aqmon")
DB_PASS = os.getenv("DB_PASS", "supersecretpassword")


def get_db_connection():
    """Establishes a connection to the PostgreSQL database."""
    while True:
        try:
            conn = psycopg2.connect(
                dbname=DB_NAME,
                user=DB_USER,
                password=DB_PASS,
                host=DB_HOST
            )
            print("Database connection successful.")
            return conn
        except psycopg2.OperationalError as e:
            print(f"Database connection failed: {e}. Retrying in 5 seconds...")
            time.sleep(5)


def on_connect(client, userdata, flags, rc):
    """The callback for when the client receives a CONNACK response from the server."""
    if rc == 0:
        print("Connected to MQTT Broker!")
        client.subscribe(MQTT_TOPIC)
    else:
        print(f"Failed to connect, return code {rc}\n")


def on_message(client, userdata, msg):
    """The callback for when a PUBLISH message is received from the server."""
    print(f"Received message from topic `{msg.topic}`")
    try:
        payload = json.loads(msg.payload.decode())
        print(f"Payload: {payload}")

        # Insert data into the database
        conn = userdata['db_conn']
        with conn.cursor() as cur:
            # This is a simple insert. In a real-world scenario, you might want
            # to check if the node exists in a metadata table first.
            insert_query = sql.SQL("""
                INSERT INTO sensor_readings (node_mac, temperature, humidity, pressure, gas_resistance)
                VALUES (%s, %s, %s, %s, %s)
            """)
            cur.execute(insert_query, (
                payload.get('node_mac'),
                payload.get('temperature'),
                payload.get('humidity'),
                payload.get('pressure'),
                payload.get('gas_resistance')
            ))
            conn.commit()
            print("Data inserted into database.")

    except json.JSONDecodeError:
        print("Error: Could not decode JSON payload.")
    except (Exception, psycopg2.Error) as error:
        print(f"Error inserting data into PostgreSQL: {error}")
        # In case of DB error, you might want to handle reconnection


def main():
    """Main function to set up MQTT client and start the loop."""
    db_conn = get_db_connection()

    client = mqtt.Client()
    client.user_data_set({'db_conn': db_conn})
    client.on_connect = on_connect
    client.on_message = on_message

    while True:
        try:
            client.connect(MQTT_BROKER, MQTT_PORT, 60)
            break
        except ConnectionRefusedError:
            print("MQTT connection refused. Retrying in 5 seconds...")
            time.sleep(5)

    client.loop_forever()

if __name__ == '__main__':
    main()