import serial
import joblib
import numpy as np
import pandas as pd
import time

# ===== SERIAL SETUP =====
ser = serial.Serial("COM8", 115200, timeout=1)
time.sleep(2)  # allow ESP to reset

# ===== LOAD MODEL =====
model = joblib.load("tyre_model.pkl")
le_tyre = joblib.load("tyre_encoder.pkl")
le_road = joblib.load("road_encoder.pkl")
feature_columns = joblib.load("feature_columns.pkl")

valid_tyres = ["street","touring","sport","offroad"]

print("✅ System Ready... Waiting for ESP data")

while True:
    try:
        line = ser.readline().decode('utf-8', errors='ignore').strip()

        # ===== FILTER GARBAGE DATA =====
        if not any(line.startswith(t) for t in valid_tyres):
            continue

        parts = line.split(",")

        if len(parts) != 4:
            continue

        tyre, pressure, vibration, shock = parts

        # ===== CONVERT TYPES =====
        pressure = float(pressure)
        vibration = float(vibration)
        shock = int(shock)

        print(f"📥 Data → Tyre:{tyre} | P:{pressure} | V:{vibration:.2f} | S:{shock}")

        # ===== ENCODING =====
        tyre_enc = le_tyre.transform([tyre])[0]
        road_enc = le_road.transform(["city"])[0]

        # ===== TYRE-SPECIFIC LOGIC =====
        if tyre == "sport":
            vib_factor, shock_factor, base_temp = 1.3, 0.8, 0.6
        elif tyre == "touring":
            vib_factor, shock_factor, base_temp = 0.8, 0.6, 0.4
        elif tyre == "offroad":
            vib_factor, shock_factor, base_temp = 1.0, 1.5, 0.5
        else:  # street
            vib_factor, shock_factor, base_temp = 1.0, 1.0, 0.5

        # ===== FEATURE ENGINEERING =====
        W_pressure = abs(pressure - 32) / 32
        W_vibration = min((vibration * vib_factor) / 1.5, 1.0)
        W_speed = W_vibration
        W_load = 0.5 + shock * shock_factor * 0.3
        W_temperature = base_temp + W_vibration * 0.2
        W_tread = 0.5 + shock * shock_factor * 0.2

        W_acceleration = W_vibration
        W_braking = shock * shock_factor * 0.4
        W_road = 0.5 + shock * shock_factor * 0.2
        W_environment = 0.4
        W_age = 0.3
        W_alignment = 0.3
        W_slip = W_vibration * 0.3
        W_grip = 0.3
        W_road_match = 0.3

        # ===== PREPARE INPUT DATA =====
        data = {
            "tyre_type": tyre_enc,
            "road_type": road_enc,
            "W_pressure": W_pressure,
            "W_temperature": W_temperature,
            "W_speed": W_speed,
            "W_load": W_load,
            "W_vibration": W_vibration,
            "W_tread": W_tread,
            "W_acceleration": W_acceleration,
            "W_braking": W_braking,
            "W_road": W_road,
            "W_environment": W_environment,
            "W_age": W_age,
            "W_alignment": W_alignment,
            "W_slip": W_slip,
            "W_grip": W_grip,
            "W_road_match": W_road_match
        }

        # 🔥 FIXED (NO WARNING)
        input_data = pd.DataFrame([[data[col] for col in feature_columns]],
                                 columns=feature_columns)

        # ===== PREDICTION =====
        life = int(model.predict(input_data)[0])

        print(f"🔮 Predicted Life: {life}")

        # ===== SEND TO ESP =====
        ser.write((str(life) + "\n").encode())
        ser.flush()

    except Exception as e:
        print("❌ Error:", e)