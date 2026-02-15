#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>
#include <Adafruit_Fingerprint.h>

// ==========================================
//               CONFIGURATION
// ==========================================

// --- WI-FI ---
#define WIFI_SSID "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"

// --- FIREBASE ---
#define API_KEY "AIzaSyDT93xIPwFDQX6yepdQlKV6oQLj7zHhcbw"
#define DATABASE_URL "https://smart-classroom-45264-default-rtdb.asia-southeast1.firebasedatabase.app"

// ==========================================
//               PIN DEFINITIONS
// ==========================================

// --- FINGERPRINT (Serial2) ---
// Yellow Wire (TX) -> GPIO 16 (RX2)
// Green Wire (RX) -> GPIO 17 (TX2)
#define FINGER_RX 16
#define FINGER_TX 17

// --- RELAYS & SENSORS ---
#define PIR_LIGHT_PIN 32  // Controls Light
#define PIR_FAN_PIN   33  // Controls Fan
#define RELAY_LIGHT_PIN 26
#define RELAY_FAN_PIN   27

// --- INPUT BUTTON ---
#define ENROLL_BUTTON_PIN 25 // Connect between Pin 25 and GND

// ==========================================
//               GLOBAL OBJECTS
// ==========================================
HardwareSerial mySerial(2);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

bool enrollmentMode = false;
bool firebaseReady = false;

unsigned long lastAttendanceCheck = 0;
const int ATTENDANCE_DELAY = 1000; // ms

void setup() {
  Serial.begin(115200);
  while (!Serial);
  delay(100);

  Serial.println("\n--- SMART CLASSROOM SYSTEM STARTING ---");

  // 1. SETUP RELAYS & PIRS
  pinMode(PIR_LIGHT_PIN, INPUT_PULLDOWN);
  pinMode(PIR_FAN_PIN, INPUT_PULLDOWN);
  pinMode(RELAY_LIGHT_PIN, OUTPUT);
  pinMode(RELAY_FAN_PIN, OUTPUT);
  
  // Start Relays OFF (Active LOW: HIGH = OFF)
  digitalWrite(RELAY_LIGHT_PIN, HIGH);
  digitalWrite(RELAY_FAN_PIN, HIGH);

  // 2. SETUP BUTTON
  pinMode(ENROLL_BUTTON_PIN, INPUT_PULLUP);

  // 3. SETUP WI-FI
  Serial.print("Connecting to Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 20) {
    Serial.print(".");
    delay(500);
    retry++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi Connected!");
    Serial.print("IP: "); Serial.println(WiFi.localIP());

    // 4. SETUP FIREBASE
    config.api_key = API_KEY;
    config.database_url = DATABASE_URL;

    // Sign up anonymously
    if (Firebase.signUp(&config, &auth, "", "")) {
      Serial.println("Firebase Auth Success");
      firebaseReady = true;
    } else {
      Serial.printf("Firebase Auth Failed: %s\n", config.signer.signupError.message.c_str());
    }
    
    Firebase.begin(&config, &auth);
    Firebase.reconnectWiFi(true);
  } else {
    Serial.println("\nWi-Fi Connection Failed. Running offline mode.");
  }

  // 5. SETUP FINGERPRINT SENSOR
  mySerial.begin(57600, SERIAL_8N1, FINGER_RX, FINGER_TX);
  finger.begin(57600);

  if (finger.verifyPassword()) {
    Serial.println("SYSTEM READY: Fingerprint Sensor Found!");
  } else {
    Serial.println("SYSTEM ERROR: Fingerprint Sensor NOT Found.");
    Serial.println("Check wiring: Yellow->16, Green->17");
    while (1) { delay(1); } // Stop here
  }

  Serial.println("---------------------------------------------");
  Serial.println("MODE: Attendance (Default)");
  Serial.println("Press the Button (Pin 25) to Enroll a New Student.");
  Serial.println("---------------------------------------------");
}

void loop() {
  // ==========================================
  // TASK 1: HANDLE PIR & RELAYS (Always Active)
  // ==========================================
  checkMotionAndRelays();

  // ==========================================
  // TASK 2: CHECK ENROLL BUTTON
  // ==========================================
  if (digitalRead(ENROLL_BUTTON_PIN) == LOW) {
    Serial.println("\n[BUTTON PRESSED] Switching to Enrollment Mode...");
    delay(1000); // Debounce delay
    handleEnrollment(); // Go to enrollment function
    Serial.println("\n[EXITING ENROLLMENT] Back to Attendance Mode.");
  }

  // ==========================================
  // TASK 3: CHECK ATTENDANCE (Normal Mode)
  // ==========================================
  if (millis() - lastAttendanceCheck > ATTENDANCE_DELAY) {
    checkAttendance();
    lastAttendanceCheck = millis();
  }
  
  delay(10); // Small loop delay
}

// ---------------------------------------------------------
// FUNCTION: PIR & RELAY CONTROL
// ---------------------------------------------------------
void checkMotionAndRelays() {
  bool motionLight = digitalRead(PIR_LIGHT_PIN);
  bool motionFan   = digitalRead(PIR_FAN_PIN);

  // LIGHT CONTROL
  if (motionLight == HIGH) {
    digitalWrite(RELAY_LIGHT_PIN, LOW); // ON
  } else {
    digitalWrite(RELAY_LIGHT_PIN, HIGH); // OFF
  }

  // FAN CONTROL
  if (motionFan == HIGH) {
    digitalWrite(RELAY_FAN_PIN, LOW); // ON
  } else {
    digitalWrite(RELAY_FAN_PIN, HIGH); // OFF
  }
}

// ---------------------------------------------------------
// FUNCTION: ATTENDANCE CHECKER (Standard Mode)
// ---------------------------------------------------------
void checkAttendance() {
  uint8_t p = finger.getImage();
  if (p != FINGERPRINT_OK) return; 

  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) return;

  p = finger.fingerFastSearch();
  
  if (p == FINGERPRINT_OK) {
    // MATCH FOUND!
    int studentId = finger.fingerID;
    Serial.println("-----------------------------");
    Serial.print("ATTENDANCE LOGGED: Student ID #"); 
    Serial.println(studentId);
    Serial.print("Confidence: "); Serial.println(finger.confidence);
    
    // SEND TO FIREBASE
    if (firebaseReady && WiFi.status() == WL_CONNECTED) {
      sendToFirebase(studentId);
    } else {
      Serial.println("Offline: Attendance not synced to cloud.");
    }
    
    Serial.println("-----------------------------");
    delay(2000); // Wait 2s to prevent multiple logs
  } else if (p == FINGERPRINT_NOTFOUND) {
    Serial.println("Access Denied: Finger not enrolled.");
    delay(1000);
  }
}

// ---------------------------------------------------------
// FUNCTION: UPLOAD TO FIREBASE
// ---------------------------------------------------------
void sendToFirebase(int id) {
  unsigned long timestamp = millis(); // Using millis as placeholder, real RTC recommended
  
  // If we can get time from server, that's better, but requires extra setup.
  // We will let the server timestamp handle it via ".sv": "timestamp"
  
  String path = "/attendance/" + String(id);
  
  FirebaseJson json;
  json.set("status", "check-in");
  // Timestamp placeholder for server value
  json.set("timestamp/.sv", "timestamp"); 
  
  // Use pushAsync to avoid blocking the loop too much
  if (Firebase.RTDB.pushJSON(&fbdo, path, &json)) {
    Serial.println("Synced to Firebase!");
  } else {
    Serial.print("Firebase Error: ");
    Serial.println(fbdo.errorReason());
  }
}

// ---------------------------------------------------------
// FUNCTION: ENROLL NEW STUDENT (Button Mode)
// ---------------------------------------------------------
void handleEnrollment() {
  Serial.println("--- ENROLLMENT MODE STARTED ---");
  Serial.println("Please type the new Student ID (1-127) in Serial Monitor and press Enter.");
  
  int id = 0;
  
  while (true) {
    checkMotionAndRelays(); 

    if (Serial.available() > 0) {
      id = Serial.parseInt();
      if (id > 0) break;
    }
  }

  Serial.print("Enrolling ID #"); Serial.println(id);
  
  Serial.println("Place finger on sensor...");
  while (!getFingerprintEnrollStep(1)); 
  
  Serial.println("Remove finger.");
  delay(2000);
  
  while (finger.getImage() != FINGERPRINT_NOFINGER) {
    checkMotionAndRelays(); 
  }

  Serial.println("Place the SAME finger again...");
  while (!getFingerprintEnrollStep(2)); 

  Serial.print("Creating model for #"); Serial.println(id);
  if (finger.createModel() == FINGERPRINT_OK) {
    if (finger.storeModel(id) == FINGERPRINT_OK) {
      Serial.println("SUCCESS! Student Enrolled.");
    } else {
      Serial.println("ERROR: Could not save to memory.");
    }
  } else {
    Serial.println("ERROR: Fingerprints did not match.");
  }
}

bool getFingerprintEnrollStep(int slot) {
  int p = finger.getImage();
  if (p != FINGERPRINT_OK) return false;

  p = finger.image2Tz(slot);
  if (p != FINGERPRINT_OK) return false;
  
  return true;
}
