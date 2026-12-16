
import os
import requests
from dotenv import load_dotenv

load_dotenv()

TOKEN = os.getenv("TELEGRAM_BOT_TOKEN")
CHAT_ID = os.getenv("TELEGRAM_CHAT_ID")

BASE_URL = f"https://api.telegram.org/bot{TOKEN}"

try:
    # Verify bot
    response = requests.get(
        f"{BASE_URL}/getMe",
        timeout=60
    ).json()

    if not response.get("ok"):
        print("Invalid bot token")
        exit()

    print("Bot:", response["result"]["username"])

    # Send test notification
    response = requests.post(
        f"{BASE_URL}/sendMessage",
        json={
            "chat_id": CHAT_ID,
            "text": "Health Monitor Test Successful"
        },
        timeout=60
    ).json()

    print("Test sent:", response.get("ok", False))

    if response.get("ok"):
        print("Telegram notification sent successfully!")
    else:
        print("Error:", response.get("description"))

except requests.exceptions.Timeout:
    print("Telegram request timed out")

except requests.exceptions.RequestException as e:
    print("Telegram network request failed:", type(e).__name__)
