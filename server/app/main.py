import os
import json
import time
import logging
import signal
import threading
from typing import Optional, List

import paho.mqtt.client as mqtt
import psycopg2
from psycopg2 import sql, pool
from fastapi import FastAPI, HTTPException
from pydantic import BaseModel, Field

# --- Logging Setup ---
logging.basicConfig(level=logging.INFO, format='%(asctime)s - %(levelname)s - %(message)s')

# --- Configuration ---
class Config:
    MQTT_BROKER = os.getenv("MQTT_BROKER", "localhost")
    MQTT_PORT = int(os.getenv("MQTT_PORT", 1883))
    MQTT_TOPIC = "aqmon/data"

    DB_HOST = os.getenv("DB_HOST", "localhost")
    DB_NAME = os.getenv("DB_NAME", "aqmon_db")
    DB_USER = os.getenv("DB_USER", "aqmon")
    DB_PASS = os.getenv("DB_PASS", "supersecretpassword")
    DB_MIN_CONN = 1
    DB_MAX_CONN = 5

config = Config()

# --- Database Abstraction Layer ---
class Database:
    """A thread-safe database connection pool manager."""
    def __init__(self):
        self.db_pool = None
        self.connect()

    def connect(self):
        """Establishes a connection pool to the PostgreSQL database."""
        while self.db_pool is None:
            try:
                self.db_pool = psycopg2.pool.ThreadedConnectionPool(
                    minconn=config.DB_MIN_CONN,
                    maxconn=config.DB_MAX_CONN,
                    dbname=config.DB_NAME,
                    user=config.DB_USER,
                    password=config.DB_PASS,
                    host=config.DB_HOST
                )
                logging.info("Database connection pool created successfully.")
            except psycopg2.OperationalError as e:
                logging.error(f"Database connection failed: {e}. Retrying in 5 seconds...")
                time.sleep(5)

    def get_conn(self):
        return self.db_pool.getconn()

    def put_conn(self, conn):
        self.db_pool.putconn(conn)

    def close_all(self):
        if self.db_pool:
            self.db_pool.closeall()
            logging.info("All database connections closed.")

    def execute_query(self, query, params=None, fetch=None):
        """Executes a query and returns the result."""
        conn = None
        try:
            conn = self.get_conn()
            with conn.cursor() as cur:
                cur.execute(query, params)
                if fetch == "one":
                    return cur.fetchone()
                if fetch == "all":
                    return cur.fetchall()
                conn.commit()
        except (Exception, psycopg2.Error) as error:
            logging.error(f"Database query failed: {error}")
            # In a real app, you might want to rollback conn.rollback()
            return None
        finally:
            if conn:
                self.put_conn(conn)

    def process_and_store_data(self, payload: dict):
        """Processes payload, registers node, and inserts sensor data."""
        node_mac = payload.get('node_mac')
        if not node_mac:
            logging.warning("Payload is missing 'node_mac'. Skipping.")
            return

        # 1. Upsert node
        upsert_node_query = sql.SQL("""
            INSERT INTO nodes (mac_address, last_seen) VALUES (%s, NOW())
            ON CONFLICT (mac_address) DO UPDATE SET last_seen = NOW();
        """)
        self.execute_query(upsert_node_query, (node_mac,))

        # 2. Insert sensor readings
        sensor_data = {k: v for k, v in payload.items() if k != 'node_mac' and v is not None}
        if not sensor_data:
            logging.info("No sensor data in payload to insert. Skipping.")
            return

        sensor_data['node_mac'] = node_mac
        columns = sensor_data.keys()
        
        insert_query = sql.SQL("INSERT INTO sensor_readings ({}) VALUES %s").format(
            sql.SQL(', ').join(map(sql.Identifier, columns))
        )
        # Use psycopg2's execute_values for efficient bulk inserts if needed,
        # but for single rows, this is fine.
        values_tuple = tuple(sensor_data[col] for col in columns)
        self.execute_query(insert_query, (values_tuple,))
        logging.info(f"Data stored for node {node_mac}")

# --- MQTT Worker ---
class MqttWorker(threading.Thread):
    """A worker thread for handling MQTT communications."""
    def __init__(self, db: Database):
        super().__init__()
        self.daemon = True
        self.db = db
        self.client = mqtt.Client()
        self.client.on_connect = self._on_connect
        self.client.on_message = self._on_message

    def _on_connect(self, client, userdata, flags, rc):
        if rc == 0:
            logging.info("Connected to MQTT Broker!")
            client.subscribe(config.MQTT_TOPIC)
        else:
            logging.error(f"Failed to connect to MQTT, return code {rc}")

    def _on_message(self, client, userdata, msg):
        logging.info(f"Received message from topic `{msg.topic}`")
        try:
            payload = json.loads(msg.payload.decode())
            self.db.process_and_store_data(payload)
        except json.JSONDecodeError:
            logging.error("Could not decode JSON payload.")
        except Exception as e:
            logging.error(f"Error processing MQTT message: {e}")

    def run(self):
        """Connects to MQTT and loops forever."""
        while True:
            try:
                self.client.connect(config.MQTT_BROKER, config.MQTT_PORT, 60)
                self.client.loop_forever()
            except ConnectionRefusedError:
                logging.error("MQTT connection refused. Retrying in 5 seconds...")
                time.sleep(5)
            except Exception as e:
                logging.error(f"MQTT client error: {e}. Reconnecting...")
                time.sleep(5)

# --- FastAPI Application ---
app = FastAPI(
    title="AQMon API",
    description="API for managing and viewing air quality monitoring nodes.",
    version="1.0.0"
)

db_manager = Database()

class NodeUpdate(BaseModel):
    location_description: Optional[str] = Field(None, example="Workshop, Area 51")
    location_x: Optional[float] = Field(None, example=12.34)
    location_y: Optional[float] = Field(None, example=56.78)

@app.on_event("startup")
def startup_event():
    """Start the MQTT worker thread on app startup."""
    mqtt_worker = MqttWorker(db=db_manager)
    mqtt_worker.start()
    logging.info("MQTT worker thread started.")

@app.on_event("shutdown")
def shutdown_event():
    """Cleanly close database connections on app shutdown."""
    db_manager.close_all()

@app.get("/api/v1/nodes", summary="Get a list of all registered nodes")
def get_all_nodes():
    query = "SELECT mac_address, location_description, location_x, location_y, first_seen, last_seen FROM nodes ORDER BY last_seen DESC;"
    nodes = db_manager.execute_query(query, fetch="all")
    if nodes is None:
        raise HTTPException(status_code=500, detail="Database error")
    return [{"mac_address": n[0], "location_description": n[1], "location_x": n[2], "location_y": n[3], "first_seen": n[4], "last_seen": n[5]} for n in nodes]

@app.get("/api/v1/nodes/{mac_address}", summary="Get details for a specific node")
def get_node_details(mac_address: str):
    query = "SELECT mac_address, location_description, location_x, location_y, first_seen, last_seen FROM nodes WHERE mac_address = %s;"
    node = db_manager.execute_query(query, (mac_address,), fetch="one")
    if not node:
        raise HTTPException(status_code=404, detail="Node not found")
    return {"mac_address": node[0], "location_description": node[1], "location_x": node[2], "location_y": node[3], "first_seen": node[4], "last_seen": node[5]}

@app.put("/api/v1/nodes/{mac_address}", summary="Update a node's metadata")
def update_node_details(mac_address: str, node_data: NodeUpdate):
    update_fields = node_data.dict(exclude_unset=True)
    if not update_fields:
        raise HTTPException(status_code=400, detail="No update data provided")

    set_clause = sql.SQL(', ').join(
        sql.SQL("{} = %s").format(sql.Identifier(key)) for key in update_fields.keys()
    )
    query = sql.SQL("UPDATE nodes SET {} WHERE mac_address = %s RETURNING mac_address;").format(set_clause)
    
    params = list(update_fields.values()) + [mac_address]
    result = db_manager.execute_query(query, params, fetch="one")

    if not result:
        raise HTTPException(status_code=404, detail="Node not found or update failed")
    return {"status": "success", "updated_mac": result[0]}

@app.get("/api/v1/nodes/{mac_address}/latest", summary="Get the latest sensor reading for a node")
def get_latest_reading(mac_address: str):
    query = "SELECT * FROM sensor_readings WHERE node_mac = %s ORDER BY timestamp DESC LIMIT 1;"
    reading = db_manager.execute_query(query, (mac_address,), fetch="one")
    if not reading:
        raise HTTPException(status_code=404, detail="No readings found for this node")
    
    # Assuming column order from init.sql
    return {
        "timestamp": reading[0],
        "node_mac": reading[1],
        "temperature": reading[2],
        "humidity": reading[3],
        "pressure": reading[4],
        "gas_resistance": reading[5],
        "co2_ppm": reading[6],
        "pm25": reading[7],
        "pm10": reading[8]
    }

@app.get("/", include_in_schema=False)
def root():
    return {"message": "Welcome to the AQMon API. Visit /docs for documentation."}

# --- Graceful Shutdown ---
def shutdown_handler(signum, frame):
    logging.info("Shutdown signal received. Cleaning up...")
    # FastAPI's shutdown event will handle db closing.
    # You can add other cleanup here if needed.
    exit(0)

signal.signal(signal.SIGINT, shutdown_handler)
signal.signal(signal.SIGTERM, shutdown_handler)

