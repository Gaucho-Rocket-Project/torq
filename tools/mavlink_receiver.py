from pymavlink import mavutil

connection = mavutil.mavlink_connection(
    "udpin:0.0.0.0:14550",
    dialect="common",
)

print("Waiting for MAVLink heartbeat...")

connection.wait_heartbeat()

print("Connected to GSE!")
print(f"System ID: {connection.target_system}")
print(f"Component ID: {connection.target_component}")