#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <espnow.h>
#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <ArduinoJson.h>  // For building JSON response

// --- Pin Definitions ---
#define TRIG_PIN D0  // GPIO16 (D0 on NodeMCU)
#define ECHO_PIN D8  // GPIO15 (D8 on NodeMCU)

#define NRF_CE_PIN D2   // GPIO4 (D2 on NodeMCU)
#define NRF_CSN_PIN D1  // GPIO5 (D1 on NodeMCU)

RF24 radio(NRF_CE_PIN, NRF_CSN_PIN);

// --- NRF Addresses (for communication with TX) ---
const byte NRF_START_SIGNAL_ADDRESS[6] = "STRT1";  // RX4 writes "start" to TX on this
const byte NRF_TX_TO_RX4_ADDRESS[6] = "TX2R4";     // TX writes "confirmation" to RX4 on this
const byte NRF_RESET_SIGNAL_ADDRESS[6] = "RSTTX";  // RX4 writes "reset" to TX on this
unsigned long finalRx4Segment = 0;                 // Store RX4-only segment

// --- Wi-Fi Hotspot ---
ESP8266WebServer server(80);
const char* ssid = "ESP_FINAL_TIMER";  // Name of your Wi-Fi hotspot
const char* password = "12345678";     // Password for your Wi-Fi hotspot (min 8 chars)

// --- ESP-NOW MAC Addresses ---
// IMPORTANT: Replace with your actual TX, RX1, RX2, and RX3 MAC Addresses!
uint8_t txMAC[] = { 0xEC, 0x64, 0xC9, 0xCD, 0xF2, 0x4E };   // Placeholder for TX's MAC Address (for NRF peers only)
uint8_t rx1MAC[] = { 0xEC, 0x64, 0xC9, 0xCE, 0x0F, 0x20 };  // Placeholder for RX1's MAC Address (for reset)
uint8_t rx2MAC[] = { 0xEC, 0x64, 0xC9, 0xCD, 0xFA, 0x6E };  // Placeholder for RX2's MAC Address (for reset)
uint8_t rx3MAC[] = { 0xEC, 0x64, 0xC9, 0xCE, 0x0F, 0xDE };  // Placeholder for RX3's MAC Address (previous hop & for reset)

// Common struct definition for all ESP modules in this scenario.
#define MAX_MEASURED_SEGMENTS 5  // For TX, RX1, RX2, RX3, RX4 (total 5 segments)

struct TimingData {
  unsigned long segmentDurations[MAX_MEASURED_SEGMENTS];  // Stores durations of each segment
  int currentSegmentCount;                                // How many segments are currently populated
  bool resetSignal;                                       // True if this data packet is a reset command
};

// A simple struct for explicit reset signal on ESP-NOW (sent from Final RX to all intermediates)
struct ResetCommand {
  int command;  // 0 for reset
};

// --- Global State Variables ---
bool timingSequenceStarted = false;       // True when RX4 initiates NRF send to TX
bool rxDataReceived = false;              // True when TimingData is received from previous hop (RX3)
TimingData finalTimingData;               // Stores the complete received and measured timing data
unsigned long rx4_data_reception_millis;  // RX4's millis() when it received data from RX3

// --- Measurement Result Variables (for status API) ---
bool timerStopped = false;
unsigned long totalDurationMs = 0;
unsigned long splitTimes[MAX_MEASURED_SEGMENTS];  // To store cumulative splits for JSON

// --- Function Prototypes ---
void handleStart();
void handleReset();
void handleStatus();
void onEspNowDataRecv(uint8_t* mac, uint8_t* data, uint8_t len);
float measureDistance();
void handleNotFound();

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // --- NRF24L01 Setup ---
  if (!radio.begin()) {
    Serial.println("❌ RX4 NRF Init Failed! Check wiring & power (add 10uF cap across NRF's VCC/GND). Halting.");
    while (1)
      ;
  }
  radio.setPALevel(RF24_PA_LOW);
  radio.setDataRate(RF24_1MBPS);
  radio.openReadingPipe(1, NRF_TX_TO_RX4_ADDRESS);
  radio.startListening();

  // --- Wi-Fi Hotspot (Access Point) Setup ---
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(ssid, password);
  Serial.print("📶 RX4 Hotspot SSID: ");
  Serial.println(ssid);
  Serial.print("📡 RX4 Hotspot IP: ");
  Serial.println(WiFi.softAPIP());

  // --- Web Server Setup ---
  server.on("/start", handleStart);
  server.on("/reset", handleReset);
  server.on("/status", handleStatus);  // New status endpoint
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("🌐 RX4 Web server started. Access http://" + WiFi.softAPIP().toString() + " to begin.");

  if (esp_now_init() != 0) {
    Serial.println("❌ RX4 ESP-NOW Init Failed! Halting.");
    while (1)
      ;
  }
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_recv_cb(onEspNowDataRecv);
  esp_now_add_peer(rx1MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0);
  esp_now_add_peer(rx2MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0);
  esp_now_add_peer(rx3MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0);

  Serial.println("✅ RX4 Ready for timing sequence.");
  // Initialize state
  memset(&finalTimingData, 0, sizeof(finalTimingData));
}

void loop() {
  server.handleClient();

  if (radio.available()) {
    int receivedConfirmationSignal;
    radio.read(&receivedConfirmationSignal, sizeof(receivedConfirmationSignal));
    if (receivedConfirmationSignal == 1) {
      Serial.println("📥 RX4: Received NRF confirmation from TX.");
    }
  }
  if (timingSequenceStarted && rxDataReceived) {
    float d = measureDistance();
    if (d > 0 && d < 20.0) {  // Object detected at RX4
      unsigned long rx4_detection_millis = millis();
      Serial.println("RX4 Ultrasonic detected object.");

      // Calculate RX4's segment duration (not added to struct!)
      unsigned long rx4Segment = millis() - rx4_data_reception_millis;
      Serial.printf("📍 RX4 Split4 (RX3 ➝ RX4): %.3f s\n", rx4Segment / 1000.0);

      Serial.println("\n🏁 RX4: OBJECT DETECTED! Timing Results:");
      Serial.println("🔹 Start: 0.000 s");
      unsigned long cumulativeMs = 0;

      // Print Split1 to Split3 (TX→RX1, RX1→RX2, RX2→RX3)
      for (int i = 0; i < finalTimingData.currentSegmentCount; i++) {
        cumulativeMs += finalTimingData.segmentDurations[i];

        Serial.printf("🔹 Split%d: %.3f s\n",i + 1, cumulativeMs / 1000.0);
      }

      // Add RX4 segment (final split)
      //cumulativeMs = rx4Segment;
      //Serial.printf("🔹 new Split%d: %.3f s\n", finalTimingData.currentSegmentCount + 1, cumulativeMs / 1000.0);

      // Total = Split4
      Serial.printf("🔸 Total Duration: %.3f s\n", cumulativeMs / 1000.0);

      // Store final RX4 segment locally
      finalRx4Segment += rx4Segment;

      // Reset flags for the next timing run
      timerStopped = true;
      timingSequenceStarted = false;
      rxDataReceived = false;
      Serial.println("✅ RX4: Timing sequence complete. Waiting for next /start trigger or /reset.");
      delay(2000);
    }
  }
  // if (timingSequenceStarted && rxDataReceived) {
  //   float d = measureDistance();
  //   if (d > 0 && d < 20.0) {
  //     unsigned long rx4_detection_millis = millis();
  //     Serial.println("RX4 Ultrasonic detected object.");

  //     unsigned long rx4Segment = millis() - rx4_data_reception_millis;
  //     Serial.printf("📍 RX4 Split4 (RX3 ➝ RX4): %.3f s\n", rx4Segment / 1000.0);

  //     Serial.println("\n🏁 RX4: OBJECT DETECTED! Timing Results:");
  //     Serial.println("🔹 Start: 0.000 s");

  //     unsigned long cumulativeMs = 0;

  //     // Print Split1 to Split3 (TX→RX1, RX1→RX2, RX2→RX3)
  //     for (int i = 0; i < finalTimingData.currentSegmentCount; i++) {
  //       cumulativeMs += finalTimingData.segmentDurations[i];
  //       Serial.printf("🔹 Split%d: %.3f s\n", i + 1, cumulativeMs / 1000.0);
  //     }


  //     // ✅ Total = last cumulative
  //     Serial.printf("🔸 Total Duration: %.3f s\n", cumulativeMs / 1000.0);

  //     finalRx4Segment += rx4Segment;

  //     timerStopped = true;
  //     timingSequenceStarted = false;
  //     rxDataReceived = false;
  //     Serial.println("✅ RX4: Timing sequence complete. Waiting for next /start trigger or /reset.");
  //     delay(2000);
  //   }
  // }
}
// --- Web Server Request Handlers ---
void handleStart() {
  int signal = 1;
  radio.stopListening();
  radio.openWritingPipe(NRF_START_SIGNAL_ADDRESS);
  bool success = radio.write(&signal, sizeof(signal));
  delay(10);
  radio.startListening();
  radio.openReadingPipe(1, NRF_TX_TO_RX4_ADDRESS);

  if (success) {
    timingSequenceStarted = true;
    timerStopped = false;  // Reset timer stopped flag
    rxDataReceived = false;
    memset(&finalTimingData, 0, sizeof(finalTimingData));  // Clear any old data
    Serial.println("\n📡 RX4: Sent NRF START signal to TX. Activating RX4 ultrasonic monitor and waiting for data from RX3...");
    server.send(200, "text/plain", "✅ Start signal sent to TX");
  } else {
    Serial.println("❌ RX4: Failed to send NRF START signal to TX. Check TX power and NRF address.");
    server.send(500, "text/plain", "❌ Failed to send START signal to TX");
  }
}

void handleReset() {
  // --- Reset RX4's own state ---
  timingSequenceStarted = false;
  rxDataReceived = false;
  timerStopped = false;
  totalDurationMs = 0;
  memset(&finalTimingData, 0, sizeof(finalTimingData));  // Clear stored data
  memset(splitTimes, 0, sizeof(splitTimes));             // Clear split times
  rx4_data_reception_millis = 0;
  Serial.println("\n🔄 RX4: Internal state reset.");
  radio.stopListening();
  radio.openWritingPipe(NRF_RESET_SIGNAL_ADDRESS);
  int resetSignalNRF = 0;
  bool nrf_sent = radio.write(&resetSignalNRF, sizeof(resetSignalNRF));
  Serial.println(nrf_sent ? "📤 RX4: Sent NRF RESET signal to TX ✅" : "❌ RX4: Failed to send NRF RESET signal to TX");
  radio.startListening();
  radio.openReadingPipe(1, NRF_TX_TO_RX4_ADDRESS);

  // --- Send ESP-NOW Reset Signal to all Intermediate RXs ---
  ResetCommand resetCmd = { 0 };  // Command 0 for reset
  esp_now_send(rx1MAC, (uint8_t*)&resetCmd, sizeof(resetCmd));
  esp_now_send(rx2MAC, (uint8_t*)&resetCmd, sizeof(resetCmd));
  esp_now_send(rx3MAC, (uint8_t*)&resetCmd, sizeof(resetCmd));
  Serial.println("📤 RX4: Sent ESP-NOW RESET signal to RX1, RX2, RX3 ✅");

  server.send(200, "text/plain", "✅ System Reset Initiated!");
}


void handleStatus() {
  StaticJsonDocument<1024> doc;  // Increased size to hold both views

  doc["timerStarted"] = timingSequenceStarted ? 1 : 0;
  doc["timerStopped"] = timerStopped ? 1 : 0;

  if (timerStopped) {
    JsonArray cumulativeArray = doc.createNestedArray("cumulativeSplits");
    JsonArray segmentArray = doc.createNestedArray("segmentSplits");

    unsigned long cumulative = 0;

    // Add segments from RX1 to RX3
    for (int i = 0; i < finalTimingData.currentSegmentCount; i++) {
      unsigned long seg = finalTimingData.segmentDurations[i];
      segmentArray.add(seg);  // Individual segment
      cumulative += seg;
      cumulativeArray.add(cumulative);  // Cumulative total up to this point
    }

    // Add RX4 segment
    segmentArray.add(finalRx4Segment);  // RX3 ➝ RX4 segment
    cumulative += finalRx4Segment;
    cumulativeArray.add(cumulative);  // Final cumulative (TX ➝ RX4)

    doc["totalDurationMS"] = cumulative;
  } else {
    doc["message"] = "Timer is running or waiting to start.";
  }

  String jsonOutput;
  serializeJson(doc, jsonOutput);
  server.send(200, "application/json", jsonOutput);
}
// void handleStatus() {
//   StaticJsonDocument<1024> doc;

//   doc["timerStarted"] = timingSequenceStarted ? 1 : 0;
//   doc["timerStopped"] = timerStopped ? 1 : 0;

//   if (timerStopped) {
//     JsonArray cumulativeArray = doc.createNestedArray("cumulativeSplits");
//     JsonArray segmentArray = doc.createNestedArray("segmentSplits");

//     unsigned long cumulative = 0;

//     for (int i = 0; i < finalTimingData.currentSegmentCount; i++) {
//       unsigned long seg = finalTimingData.segmentDurations[i];
//       segmentArray.add(seg);
//       cumulative += seg;
//       cumulativeArray.add(cumulative);
//     }

//     if (finalRx4Segment > 0) {
//       segmentArray.add(finalRx4Segment);
//       cumulative += finalRx4Segment; // ✅ Correct cumulative sum
//       cumulativeArray.add(cumulative);
//     }

//     doc["totalDurationMS"] = cumulative;
//   } else {
//     doc["message"] = "Timer is running or waiting to start.";
//   }

//   String jsonOutput;
//   serializeJson(doc, jsonOutput);
//   server.send(200, "application/json", jsonOutput);
// }

void handleNotFound() {
  server.send(404, "text/plain", "404: Not Found");
}
void onEspNowDataRecv(uint8_t* mac, uint8_t* data, uint8_t len) {
  if (len == sizeof(TimingData)) {
    memcpy(&finalTimingData, data, sizeof(finalTimingData));
    if (finalTimingData.resetSignal) {  // If a reset signal was forwarded (less likely with direct reset)
      timingSequenceStarted = false;
      rxDataReceived = false;
      timerStopped = false;
      totalDurationMs = 0;
      memset(&finalTimingData, 0, sizeof(finalTimingData));
      memset(splitTimes, 0, sizeof(splitTimes));
      rx4_data_reception_millis = 0;
      Serial.println("\n🔄 RX4 received FORWARDED ESP-NOW RESET signal. Resetting state.");
      return;
    }

    rx4_data_reception_millis = millis();
    rxDataReceived = true;
    Serial.printf("📥 RX4: Received data from RX3. Current segments: %d. Now monitoring for RX4 detection.\n",
                  finalTimingData.currentSegmentCount);
  } else {
    Serial.print("RX4: Received ESP-NOW data of unexpected length: ");
    Serial.println(len);
  }
}
float measureDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 20000);
  if (duration == 0) return -1;
  return duration * 0.034 / 2;
}