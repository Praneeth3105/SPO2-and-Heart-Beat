# Paste this block into app.py BEFORE the if __name__ == '__main__' block.
from flask import request
_demo_lock = threading.Lock()
_demo_last = None

@app.post('/api/demo-notification')
def demo_notification():
    global _demo_last
    # Restrict this test endpoint to the computer running Flask.
    if request.remote_addr not in ('127.0.0.1', '::1') or not request.is_json:
        return jsonify(message='Demo is available on localhost only.'), 403
    with _demo_lock:
        now = time.monotonic()
        if _demo_last is not None and now - _demo_last < 30:
            return jsonify(message='Please wait 30 seconds between demo tests.'), 429
        _demo_last = now
    ok = telegram('DEMO TEST — Smart Health Monitor\nSimulated heart rate: 115 BPM\nSimulated SpO2: 92%\nThis is a test notification, not a real patient alert.')
    return jsonify(message='Demo notification sent successfully.' if ok else 'Telegram delivery failed. Check .env and internet connection.'), 200 if ok else 502
