
from flask import Flask, jsonify, render_template, send_file, request
from pathlib import Path
from datetime import datetime

import csv
import io
import math
import os
import threading
import time
import requests
import joblib
import firebase_admin

from firebase_admin import credentials, db
from dotenv import load_dotenv


# ==========================================
# 1. APPLICATION CONFIGURATION
# ==========================================

BASE = Path(__file__).resolve().parent
load_dotenv(BASE / ".env")

app = Flask(__name__)


# ==========================================
# 2. FIREBASE CONFIGURATION
# ==========================================

firebase_admin.initialize_app(
    credentials.Certificate(
        str(BASE / "firebase_key.json")
    ),
    {
        "databaseURL": "https://warable-health-monitoring-default-rtdb.europe-west1.firebasedatabase.app"
    }
)

ref = db.reference("health_monitor/readings")


# ==========================================
# 3. MACHINE LEARNING MODEL
# ==========================================

model = joblib.load(BASE / "model.joblib")


# ==========================================
# 4. GLOBAL VARIABLES
# ==========================================

lock = threading.Lock()

rows = []

state = {
    "connection": "Waiting for Firebase",
    "telegram": "Not sent"
}

TEMP_LOW = 28
TEMP_HIGH = 36

HEART_LOW = 60
HEART_HIGH = 100
SPO2_LOW = 95

ALERT_COOLDOWN = 60
DEMO_COOLDOWN = 30

_demo_lock = threading.Lock()
_demo_last = None


# ==========================================
# 5. SENSOR VALUE VALIDATION
# ==========================================

def number(d, key, flag, lo, hi):

    v = d.get(key)

    if (
        d.get(flag) is True
        and type(v) in (int, float)
        and math.isfinite(v)
        and lo <= v <= hi
    ):
        return v

    return None


# ==========================================
# 6. SENSOR PROCESSING AND ML PREDICTION
# ==========================================

def process(key, d):

    ts = d.get("timestamp")

    if (
        type(ts) not in (int, float)
        or not math.isfinite(ts)
        or ts <= 0
    ):
        return None

    h = number(
        d, "heart_rate", "heart_valid", 1, 250
    )

    o = number(
        d, "spo2", "spo2_valid", 1, 100
    )

    t = number(
        d, "temperature", "temp_valid", -55, 125
    )

    contact = d.get("finger_present") is True

    if not contact:
        h = o = t = None

    issues = []

    if h is not None:

        if h < HEART_LOW:
            issues.append(
                "Heart rate below resting reference range"
            )

        elif h > HEART_HIGH:
            issues.append(
                "Heart rate above resting reference range"
            )

    if o is not None and o < SPO2_LOW:
        issues.append("Low oxygen reading")

    prediction = "Waiting for valid readings"

    if h is not None and o is not None:

        if 30 <= h <= 180 and 70 <= o <= 100:

            try:
                prediction = str(
                    model.predict([[h, o]])[0]
                )

            except Exception as e:
                prediction = "ML prediction unavailable"
                print("ML Error:", type(e).__name__)

        else:
            prediction = "Outside ML training range"

    if t is None:
        temperature_status = "Waiting"

    elif TEMP_LOW <= t <= TEMP_HIGH:
        temperature_status = "Within demo range"

    else:
        temperature_status = (
            "Outside contact-temperature demo range; "
            "check sensor placement"
        )

    return {
        "id": key,
        "timestamp": ts,
        "time": datetime.fromtimestamp(
            ts / 1000
        ).astimezone().isoformat(timespec="seconds"),

        "heart_rate": h,
        "spo2": o,
        "temperature": t,
        "prediction": prediction,
        "issues": issues,
        "temperature_status": temperature_status,
        "contact": contact
    }


# ==========================================
# 7. TELEGRAM NOTIFICATION FUNCTION
# ==========================================

def telegram(message):

    token = os.getenv("TELEGRAM_BOT_TOKEN")
    chat = os.getenv("TELEGRAM_CHAT_ID")

    if not token or not chat:

        print("Telegram credentials missing in .env")

        return False

    try:

        url = (
            f"https://api.telegram.org/"
            f"bot{token}/sendMessage"
        )

        response = requests.post(
            url,
            json={
                "chat_id": chat,
                "text": message
            },
            timeout=10
        )

        if response.ok and response.json().get("ok") is True:

            print("Telegram notification sent successfully")

            return True

        print(
            "Telegram delivery failed:",
            response.status_code
        )

        return False

    except (requests.RequestException, ValueError) as e:

        print("Telegram Error:", type(e).__name__)

        return False


# ==========================================
# 8. DEMO TELEGRAM NOTIFICATION
# ==========================================

@app.post("/api/demo-notification")
def demo_notification():

    global _demo_last

    # Allow demo notifications only from localhost.

    if (
        request.remote_addr not in ("127.0.0.1", "::1")
        or not request.is_json
    ):

        return jsonify(
            message="Demo is available on localhost only."
        ), 403

    # Prevent repeated demo notifications.

    with _demo_lock:

        now = time.monotonic()

        if (
            _demo_last is not None
            and now - _demo_last < DEMO_COOLDOWN
        ):

            return jsonify(
                message="Please wait 30 seconds between demo tests."
            ), 429

        _demo_last = now

    message = (
        "🧪 DEMO TEST — SMART HEALTH MONITOR\n\n"
        "Simulated Heart Rate: 115 BPM\n"
        "Simulated SpO2: 92%\n"
        "Simulated Temperature: 33°C\n\n"
        "Status: TEST NOTIFICATION\n\n"
        "Telegram notification system test.\n"
        "This is simulated data, not a real patient alert."
    )

    ok = telegram(message)

    with lock:

        state["telegram"] = (
            "Demo notification sent"
            if ok
            else "Demo notification failed"
        )

    if ok:

        return jsonify(
            message="Demo notification sent successfully."
        ), 200

    return jsonify(
        message=(
            "Telegram delivery failed. "
            "Check .env and internet connection."
        )
    ), 502


# ==========================================
# 9. FIREBASE LIVE DATA SYNCHRONIZATION
# ==========================================

def sync():

    last_id = None
    last_ts = 0
    count = 0
    last_alert = None

    while True:

        try:

            data = (
                ref.order_by_key()
                .limit_to_last(60)
                .get()
                or {}
            )

            new = []

            for key, value in sorted(data.items()):

                if isinstance(value, dict):

                    reading = process(key, value)

                    if reading is not None:
                        new.append(reading)

            new.sort(
                key=lambda r: r["timestamp"]
            )

            with lock:

                rows[:] = new

                state["connection"] = (
                    "Firebase connected"
                )

            if not new:
                count = 0

            if new:

                r = new[-1]

                age = (
                    time.time()
                    - r["timestamp"] / 1000
                )

                # Reject stale or future readings.

                if not 0 <= age <= 15:

                    count = 0

                elif r["id"] != last_id:

                    if not (
                        0 < r["timestamp"] - last_ts <= 15000
                    ):
                        count = 0

                    last_id = r["id"]
                    last_ts = r["timestamp"]

                    valid = (
                        r["heart_rate"] is not None
                        and r["spo2"] is not None
                    )

                    if valid and r["issues"]:

                        count += 1

                    else:

                        count = 0

                    cooldown_complete = (
                        last_alert is None
                        or time.monotonic() - last_alert
                        >= ALERT_COOLDOWN
                    )

                    # Send alert after two abnormal readings.

                    if count >= 2 and cooldown_complete:

                        message = (
                            "⚠️ SMART HEALTH MONITOR ALERT\n\n"
                            f"Heart Rate: {r['heart_rate']} BPM\n"
                            f"SpO2: {r['spo2']}%\n"
                            f"Contact Temperature: "
                            f"{r['temperature']} °C\n\n"
                            f"ML Prediction: {r['prediction']}\n\n"
                            "Sensor Warnings:\n"
                            + "\n".join(r["issues"])
                            + "\n\n"
                            "Prototype sensor alert, not a diagnosis.\n"
                            "Recheck with a reliable device. "
                            "Seek medical advice if persistent. "
                            "If severe breathlessness, chest pain "
                            "or fainting occurs, seek emergency care now."
                        )

                        ok = telegram(message)

                        with lock:

                            state["telegram"] = (
                                "Alert sent"
                                if ok
                                else "Alert failed or not configured"
                            )

                        last_alert = time.monotonic()

        except Exception as e:

            count = 0

            with lock:

                state["connection"] = (
                    "Firebase sync failed"
                )

            print("Sync Error:", type(e).__name__)

        time.sleep(2)


# ==========================================
# 10. DASHBOARD ROUTE
# ==========================================

@app.get("/")
def home():

    return render_template("index.html")


# ==========================================
# 11. LIVE SENSOR DATA API
# ==========================================

@app.get("/api/readings")
def history():

    with lock:

        return jsonify({
            "rows": rows,
            "status": state
        })


# ==========================================
# 12. CSV DOWNLOAD
# ==========================================

@app.get("/download")
def download():

    with lock:

        snapshot = list(rows)

    f = io.StringIO()

    fields = [
        "time",
        "heart_rate",
        "spo2",
        "temperature",
        "prediction",
        "temperature_status"
    ]

    writer = csv.DictWriter(
        f,
        fieldnames=fields,
        extrasaction="ignore"
    )

    writer.writeheader()
    writer.writerows(snapshot)

    return send_file(
        io.BytesIO(f.getvalue().encode()),
        mimetype="text/csv",
        as_attachment=True,
        download_name="health_readings.csv"
    )


# ==========================================
# 13. START APPLICATION
# ==========================================

if __name__ == "__main__":

    print("=" * 55)
    print("SMART WEARABLE HEALTH MONITORING SYSTEM")
    print("Firebase + Machine Learning + Telegram")
    print("=" * 55)

    print("Dashboard: http://127.0.0.1:5000")

    print(
        "Telegram:",
        "Configured"
        if (
            os.getenv("TELEGRAM_BOT_TOKEN")
            and os.getenv("TELEGRAM_CHAT_ID")
        )
        else "Not configured"
    )

    threading.Thread(
        target=sync,
        daemon=True
    ).start()

    app.run(
        host="127.0.0.1",
        port=5000,
        debug=False,
        use_reloader=False
    )
