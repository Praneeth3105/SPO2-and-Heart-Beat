# IoT and ML-Based Smart Health Monitoring System

An intelligent health monitoring prototype that integrates IoT, Machine Learning, Firebase Cloud, and Telegram notifications to monitor vital health parameters in real time.

## Project Overview

The Smart Health Monitoring System uses an ESP32 microcontroller and biomedical sensors to collect heart rate, blood oxygen saturation (SpO2), and contact temperature readings.

The collected sensor data is transmitted to Firebase Realtime Database and retrieved by a Python Flask application. A Machine Learning model based on the Decision Tree algorithm analyzes the readings, while reference-range checks identify abnormal conditions.

The system provides a web-based monitoring dashboard and automatically sends Telegram notifications when configured abnormal-reading conditions are detected.

## Features

- Real-time heart rate monitoring
- Blood oxygen saturation (SpO2) monitoring
- Contact temperature monitoring
- ESP32-based wireless communication
- OLED display for sensor readings
- Firebase Realtime Database integration
- Machine Learning-based health reading classification
- Decision Tree classification algorithm
- Interactive web monitoring dashboard
- Automatic Telegram alert notifications
- Sensor validity and contact detection
- Abnormal-reading detection
- Alert cooldown to reduce repeated notifications
- Local network dashboard accessibility

## Hardware Requirements

| Component | Purpose |
|---|---|
| ESP32 | Microcontroller and Wi-Fi communication |
| MAX30102 | Heart rate and SpO2 measurement |
| DS18B20 | Contact temperature measurement |
| OLED Display | Real-time sensor reading display |
| 4.7kΩ Resistor | DS18B20 pull-up resistor |
| Breadboard | Circuit connections |
| Jumper Wires | Hardware interfacing |
| USB Cable | Programming and power supply |

## Software Requirements

- Python 3.10 or above
- Arduino IDE
- Visual Studio Code
- Firebase Realtime Database
- Telegram Bot API
- Git and GitHub
- Web browser

## Technologies Used

| Technology | Application |
|---|---|
| ESP32 | IoT data collection |
| Embedded C++ | Microcontroller programming |
| Python | Backend development |
| Flask | Web application framework |
| HTML | Website structure |
| CSS | Website styling |
| JavaScript | Dynamic dashboard updates |
| Firebase | Cloud data storage |
| Scikit-learn | Machine Learning |
| Decision Tree | Health reading classification |
| Joblib | Model storage and loading |
| Telegram Bot API | Alert notifications |
| Python-dotenv | Environment variable management |

## System Architecture

```mermaid
flowchart TD
    A[MAX30102 Sensor] --> D[ESP32]
    B[DS18B20 Sensor] --> D
    D --> C[OLED Display]
    D --> E[Firebase Realtime Database]
    E --> F[Python Flask Backend]
    F --> G[Decision Tree ML Model]
    F --> H[Reference Range Analysis]
    G --> I[Web Dashboard]
    H --> I
    H --> J{Abnormal Condition}
    J -->|Yes| K[Telegram Notification]
    J -->|No| L[Continue Monitoring]
```

## Project Working

1. The MAX30102 sensor collects heart rate and SpO2 readings.
2. The DS18B20 sensor measures contact temperature.
3. The ESP32 processes the sensor readings and displays them on the OLED.
4. Valid sensor readings are transmitted to Firebase using Wi-Fi.
5. The Flask backend retrieves the latest readings from Firebase.
6. The Machine Learning model classifies heart rate and SpO2 readings.
7. Reference-range analysis checks for abnormal sensor values.
8. The web dashboard displays the latest monitoring results.
9. Telegram notifications are generated when configured abnormal conditions persist.
10. The system continues monitoring incoming sensor readings.

## Machine Learning Model

The project uses a Decision Tree Classifier to analyze health parameters.

### Input Features

- Heart Rate (BPM)
- Blood Oxygen Saturation (SpO2 %)

### Model Workflow

- Dataset preparation
- Data preprocessing
- Feature selection
- Model training
- Model evaluation
- Model serialization using Joblib
- Real-time prediction using sensor readings

The model is trained using synthetic demonstration data. Contact temperature is evaluated separately through configurable reference-range checks.

## Firebase Configuration

1. Open the Firebase Console.
2. Create or select a Firebase project.
3. Enable Firebase Realtime Database.
4. Open Project Settings.
5. Navigate to Service Accounts.
6. Generate a new private key.
7. Download the JSON credentials file.
8. Rename the downloaded file to `firebase_key.json`.
9. Place the file in the root project directory.
10. Update the Firebase database URL in `app.py` and the ESP32 program as required.

Firebase Console: https://console.firebase.google.com/

## Telegram Bot Configuration

1. Open Telegram and search for `@BotFather`.
2. Send the `/newbot` command or select an existing bot using `/mybots`.
3. Copy the complete bot token, including the numerical prefix and colon.
4. Open the created bot.
5. Send `/start` and a test message.
6. Retrieve the private chat ID using the Telegram `getUpdates` API.
7. Create a `.env` file in the project root directory.

Add the following configuration:

```env
TELEGRAM_BOT_TOKEN=YOUR_COMPLETE_BOT_TOKEN
TELEGRAM_CHAT_ID=YOUR_PRIVATE_CHAT_ID
```

Verify the bot connection using:

```powershell
.\venv\Scripts\python.exe test_telegram.py
```

Expected output:

```text
Bot: YourBotUsername
Test sent: True
```

## Installation and Setup

### Step 1: Clone the Repository

```bash
git clone https://github.com/YOUR_USERNAME/Health-Monitor.git
cd Health-Monitor
```

Alternatively, download the repository ZIP file and extract it.

### Step 2: Create a Virtual Environment

```powershell
python -m venv venv
```

### Step 3: Activate the Virtual Environment

Windows PowerShell:

```powershell
.\venv\Scripts\Activate.ps1
```

Windows Command Prompt:

```cmd
venv\Scripts\activate.bat
```

### Step 4: Install Required Libraries

```powershell
python -m pip install -r requirements.txt
```

If virtual environment activation is restricted, use:

```powershell
.\venv\Scripts\python.exe -m pip install -r requirements.txt
```

### Step 5: Configure Credentials

Create or obtain the following files:

- `firebase_key.json`
- `.env`

Place both files in the root project directory.

### Step 6: Configure ESP32

- Open the ESP32 program in Arduino IDE.
- Install the required sensor and display libraries.
- Configure the Wi-Fi credentials.
- Configure the Firebase connection.
- Select the appropriate ESP32 board and COM port.
- Upload the program.
- Open Serial Monitor to verify sensor readings and connectivity.

### Step 7: Test Telegram Notifications

```powershell
.\venv\Scripts\python.exe test_telegram.py
```

### Step 8: Start the Flask Application

```powershell
.\venv\Scripts\python.exe app.py
```

Open the following URL in your browser:

http://127.0.0.1:5000

## Web Dashboard

The web dashboard provides:

- Live heart rate readings
- Live SpO2 readings
- Contact temperature readings
- Sensor validity information
- Machine Learning prediction results
- Reference-range status
- Abnormal condition indications
- Real-time Firebase data updates

## Telegram Alert System

The Telegram alert system provides automatic notifications when configured abnormal conditions are detected.

The alert mechanism uses valid sensor readings, consecutive abnormal readings, and a cooldown interval to reduce unnecessary repeated notifications.

## Troubleshooting

| Problem | Solution |
|---|---|
| Firebase key not found | Place `firebase_key.json` in the project root |
| Invalid Telegram token | Verify the complete token, including the colon |
| Telegram chat not found | Verify the private chat ID and send `/start` |
| Telegram network request failed | Check connectivity and request timeout |
| Python module not found | Install the required libraries |
| Sensor readings unavailable | Check wiring and sensor contact |
| Firebase data not updating | Verify Wi-Fi and Firebase configuration |
| Dashboard not opening | Ensure the Flask server is running |

## Stopping the Application

Press `Ctrl + C` in the terminal to stop the Flask server.

To deactivate the virtual environment:

```powershell
deactivate
```

## Applications

- Remote health monitoring prototypes
- IoT-based biomedical projects
- Wearable health monitoring research
- Real-time sensor data visualization
- Machine Learning demonstrations
- Academic and engineering projects

## Advantages

- Real-time wireless monitoring
- Low-cost hardware implementation
- Cloud-based data accessibility
- Automated notification system
- Integration of IoT and Machine Learning
- User-friendly web interface
- Modular and expandable architecture

## Future Enhancements

- ECG monitoring and arrhythmia classification
- GPS-based location monitoring
- Mobile application integration
- Historical health data visualization
- Multi-user authentication
- Clinically validated Machine Learning models
- Battery-powered wearable implementation
- Secure remote dashboard deployment

## Security

Do not publish Firebase service account credentials, Telegram bot tokens, Wi-Fi passwords, or other private credentials.

Use environment variables and local configuration files to protect sensitive information.

## Disclaimer

This project is developed for educational, academic, and research demonstration purposes. The sensors and Machine Learning model are not clinically validated. Contact temperature readings should not be interpreted as core body temperature.

The system is not a medical diagnostic device and should not replace professional medical advice, certified medical equipment, or emergency services.

## Conclusion

The IoT and ML-Based Smart Health Monitoring System demonstrates the integration of embedded systems, cloud computing, Machine Learning, web development, and automated notifications into a unified real-time monitoring platform.