#ifndef CONFIG_H
#define CONFIG_H

// Firebase Realtime Database configuration
#define DATABASE_URL    "https://your-project-id-default-rtdb.region.firebasedatabase.app/"
#define DATABASE_SECRET "YOUR_FIREBASE_DATABASE_SECRET"

// Wi-Fi provisioning AP name (used by WiFiManager if no credentials are stored)
const char* SETUP_AP_NAME = "Memory-Box-Setup";

// NTP timezone offset in seconds (default: UTC+3)
const long TIMEZONE_OFFSET_SEC = 3 * 3600;

#endif