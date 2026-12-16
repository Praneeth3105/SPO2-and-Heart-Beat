from flask import Flask, jsonify, render_template, send_file
from pathlib import Path
from datetime import datetime
import csv, io, math, os, threading, time
import requests, joblib, firebase_admin
from firebase_admin import credentials, db
from dotenv import load_dotenv
BASE=Path(__file__).resolve().parent
load_dotenv(BASE/'.env')
app=Flask(__name__)
firebase_admin.initialize_app(credentials.Certificate(str(BASE/'firebase_key.json')), {'databaseURL':'https://warable-health-monitoring-default-rtdb.europe-west1.firebasedatabase.app'})
ref=db.reference('health_monitor/readings')
model=joblib.load(BASE/'model.joblib')
lock=threading.Lock()
rows=[]
state={'connection':'Waiting for Firebase','telegram':'Not sent'}
TEMP_LOW,TEMP_HIGH=28,36

def number(d,key,flag,lo,hi):
    v=d.get(key)
    return v if d.get(flag) is True and type(v) in (int,float) and math.isfinite(v) and lo<=v<=hi else None

def process(key,d):
    ts=d.get('timestamp')
    if type(ts) not in (int,float) or not math.isfinite(ts) or ts<=0: return None
    h=number(d,'heart_rate','heart_valid',1,250)
    o=number(d,'spo2','spo2_valid',1,100)
    t=number(d,'temperature','temp_valid',-55,125)
    contact=d.get('finger_present') is True
    if not contact: h=o=t=None
    issues=[]
    if h is not None and not 60<=h<=100: issues.append('Heart rate outside resting reference range')
    if o is not None and o<95: issues.append('Low oxygen reading')
    prediction='Waiting for valid readings'
    if h is not None and o is not None:
        prediction=str(model.predict([[h,o]])[0]) if 30<=h<=180 and 70<=o<=100 else 'Outside ML training range'
    return dict(id=key,timestamp=ts,time=datetime.fromtimestamp(ts/1000).astimezone().isoformat(timespec='seconds'),heart_rate=h,spo2=o,temperature=t,prediction=prediction,issues=issues,temperature_status='Waiting' if t is None else 'Within demo range' if TEMP_LOW<=t<=TEMP_HIGH else 'Outside contact-temperature demo range; check sensor placement',contact=contact)

def telegram(message):
    token=os.getenv('TELEGRAM_BOT_TOKEN'); chat=os.getenv('TELEGRAM_CHAT_ID')
    if not token or not chat: return False
    try:
        r=requests.post(f'https://api.telegram.org/bot{token}/sendMessage',json={'chat_id':chat,'text':message},timeout=10)
        return r.ok and r.json().get('ok') is True
    except requests.RequestException: return False

def sync():
    last_id=None; last_ts=0; count=0; last_alert=0
    while True:
        try:
            data=ref.order_by_key().limit_to_last(60).get() or {}
            new=[r for k,d in sorted(data.items()) if isinstance(d,dict) and (r:=process(k,d)) is not None]
            new.sort(key=lambda r:r['timestamp'])
            with lock:
                rows[:]=new; state['connection']='Firebase connected'
            if new:
                r=new[-1]; age=time.time()-r['timestamp']/1000
                if not 0<=age<=15: count=0
                elif r['id']!=last_id:
                    if r['timestamp']-last_ts>15000: count=0
                    last_id=r['id']; last_ts=r['timestamp']
                    valid=r['heart_rate'] is not None and r['spo2'] is not None
                    count=count+1 if valid and r['issues'] else 0
                    if count>=2 and time.monotonic()-last_alert>=60:
                        msg='Health monitor prototype: abnormal sensor readings\n'+'; '.join(r['issues'])+f"\nHR: {r['heart_rate']} BPM\nSpO2: {r['spo2']}%\nRecheck with a reliable device. Seek medical advice if persistent. If severe breathlessness, chest pain or fainting, seek emergency care now."
                        ok=telegram(msg)
                        with lock: state['telegram']='Alert sent' if ok else 'Alert failed or not configured'
                        last_alert=time.monotonic()
        except Exception as e:
            count=0
            with lock: state['connection']='Firebase sync failed'
            print('Sync error:',type(e).__name__)
        time.sleep(2)

@app.get('/')
def home(): return render_template('index.html')
@app.get('/api/readings')
def history():
    with lock: return jsonify({'rows':rows,'status':state})
@app.get('/download')
def download():
    with lock: snapshot=list(rows)
    f=io.StringIO(); fields=['time','heart_rate','spo2','temperature','prediction','temperature_status']; w=csv.DictWriter(f,fieldnames=fields,extrasaction='ignore'); w.writeheader(); w.writerows(snapshot)
    return send_file(io.BytesIO(f.getvalue().encode()),mimetype='text/csv',as_attachment=True,download_name='health_readings.csv')
if __name__=='__main__':
    threading.Thread(target=sync,daemon=True).start()
    app.run(host='0.0.0.0',port=5000,debug=False,use_reloader=False)
