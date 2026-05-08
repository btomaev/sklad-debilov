-- Enable the TimescaleDB extension
CREATE EXTENSION IF NOT EXISTS timescaledb;

-- Table for storing node metadata
CREATE TABLE nodes (
    id SERIAL PRIMARY KEY,
    mac_address MACADDR UNIQUE NOT NULL,
    location_description TEXT,
    location_x REAL,
    location_y REAL,
    first_seen TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    last_seen TIMESTAMPTZ
);

-- Table for storing time-series sensor readings
CREATE TABLE sensor_readings (
    "timestamp" TIMESTAMPTZ NOT NULL DEFAULT NOW(),
    node_mac MACADDR NOT NULL,
    temperature REAL,
    humidity REAL,
    pressure REAL,
    gas_resistance REAL,
    co2_ppm INTEGER,
    pm25 REAL,
    pm10 REAL
);

-- Convert the sensor_readings table into a hypertable, partitioned by time
SELECT create_hypertable('sensor_readings', 'timestamp');

-- Add an index for faster queries on node_mac
CREATE INDEX ON sensor_readings (node_mac, "timestamp" DESC);