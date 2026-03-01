// #include <ESP8266WiFi.h>
// #include <ESP8266WebServer.h>
// #include <espnow.h>
// #include <SPI.h>
// #include <nRF24L01.h>
// #include <RF24.h>
// #include <ArduinoJson.h>
// unsigned long storedRx2SegmentDurationMillis = 0;

// bool timerCompleted = false;
// // --- Pin Definitions ---
// #define TRIG_PIN D0 // GPIO16 (D0 on NodeMCU)
// #define ECHO_PIN D8 // GPIO15 (D8 on NodeMCU, requires 10k pull-down if used as output during boot)

// #define NRF_CE_PIN D2  // GPIO4 (D2 on NodeMCU)
// #define NRF_CSN_PIN D1 // GPIO5 (D1 on NodeMCU)

// RF24 radio(NRF_CE_PIN, NRF_CSN_PIN);

// // --- NRF Addresses ---
// const byte NRF_START_SIGNAL_ADDRESS[6] = "STRT1"; // RX2 writes "start" to TX on this
// const byte NRF_TX_TO_RX2_ADDRESS[6] = "TX2R2";    // TX writes "confirmation" to RX2 on this (RX2 reads on this)
// const byte NRF_RESET_SIGNAL_ADDRESS[6] = "RSTTX"; // RX2 writes "reset" to TX on this

// // --- Wi-Fi Hotspot ---
// ESP8266WebServer server(80); // Web server listens on port 80
// const char* ssid = "ESP_RX2_TIMER"; // Name of your Wi-Fi hotspot
// const char* password = "12345678"; // Password for your Wi-Fi hotspot (min 8 chars)

// // --- ESP-NOW MAC Addresses ---
// // IMPORTANT: Replace with your actual RX1 MAC Address!
// uint8_t rx1MAC[] = {0xEC, 0x64, 0xC9, 0xCE, 0x0F, 0xDE}; // Example MAC, update with your RX1's MAC

// // --- Data Structs ---
// // Data structure for receiving data from RX1 (now containing durations)
// struct Rx1ToRx2Data {
//   unsigned long txSegmentDurationMillis;    // TX's calculated segment duration
//   unsigned long rx1SegmentDurationMillis;   // RX1's calculated segment duration
// };

// // --- Global State Variables ---
// bool timingSequenceStarted = false; // True when RX2 initiates NRF send to TX (activates RX2 ultrasonic)
// bool rx1DataReceived = false;     // True when Rx1ToRx2Data is received from RX1
// unsigned long storedTxSegmentDurationMillis = 0;  // Stores TX's segment duration from RX1's data
// unsigned long storedRx1SegmentDurationMillis = 0; // Stores RX1's segment duration from RX1's data
// unsigned long rx2_rx1_data_reception_millis;      // RX2's millis() when it received data from RX1

// // --- Function Prototypes ---
// void handleStart();      // Web server handler for the /start endpoint
// void handleReset();      // Web server handler for the /reset endpoint
// void onEspNowDataRecv(uint8_t* mac, uint8_t* data, uint8_t len); // ESP-NOW receive callback
// float measureDistance(); // Distance measurement function
// void handleNotFound();   // Web server handler for invalid requests
// unsigned long calculateTimeDiff(unsigned long timeLater, unsigned long timeEarlier) {
//     if (timeLater >= timeEarlier) {
//         return timeLater - timeEarlier;
//     } else {
//         return (0xFFFFFFFFUL - timeEarlier) + timeLater + 1;
//     }
// }

// void setup() {
//   Serial.begin(115200);
//   pinMode(TRIG_PIN, OUTPUT);
//   pinMode(ECHO_PIN, INPUT);

//   // --- NRF24L01 Setup ---
//   if (!radio.begin()) {
//     Serial.println("❌ RX2 NRF Init Failed! Check wiring & power (add 10uF cap across NRF's VCC/GND). Halting.");
//     while (1); // Halt if NRF fails to initialize
//   }
//   radio.setPALevel(RF24_PA_LOW);
//   radio.setDataRate(RF24_1MBPS);
//   radio.openReadingPipe(1, NRF_TX_TO_RX2_ADDRESS); // RX2 listens for TX's confirmation signal
//   radio.startListening();

//   // --- Wi-Fi Hotspot (Access Point) Setup ---
//   WiFi.mode(WIFI_AP_STA); // Enable both AP and Station mode (AP for web server, STA for ESP-NOW)
//   WiFi.softAP(ssid, password);
//   Serial.print("📶 RX2 Hotspot SSID: ");
//   Serial.println(ssid);
//   Serial.print("📡 RX2 Hotspot IP: ");
//   Serial.println(WiFi.softAPIP());

//   // --- Web Server Setup ---
//   server.on("/start", handleStart); // Register handler for the /start endpoint
//   server.on("/reset", handleReset); // Register handler for the /reset endpoint
//   server.on("/status", handleStatus);

//   server.onNotFound(handleNotFound); // Register handler for any other requests
//   server.begin(); // Start the web server
//   Serial.println("🌐 RX2 Web server started at /start and /reset");
//   Serial.println("Access http://" + WiFi.softAPIP().toString() + "/start to begin a timing run.");
//   Serial.println("Access http://" + WiFi.softAPIP().toString() + "/reset to reset the system.");

//   // --- ESP-NOW Setup ---
//   if (esp_now_init() != 0) {
//     Serial.println("❌ RX2 ESP-NOW Init Failed! Halting.");
//     while(1); // Halt if ESP-NOW fails to initialize
//   }
//   esp_now_set_self_role(ESP_NOW_ROLE_COMBO); // RX2 acts as combo (slave to RX1, master for calculations)
//   esp_now_register_recv_cb(onEspNowDataRecv); // Register the callback for received ESP-NOW data

//   // Add RX1 as a peer to send ESP-NOW reset to it
//   if (esp_now_add_peer(rx1MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0) != 0) { // Channel 1, no encryption
//     Serial.println("❌ RX2: Failed to add RX1 as ESP-NOW peer for reset.");
//   } else {
//     Serial.println("✅ RX2: RX1 added as ESP-NOW peer for reset.");
//   }

//   Serial.println("✅ RX2 Ready for timing sequence.");
// }

// void loop() {
//   server.handleClient(); // Handle incoming web client requests

//   // Check for incoming NRF data from TX (TX's confirmation, not for main timing)
//   if (radio.available()) {
//     int receivedConfirmationSignal;
//     radio.read(&receivedConfirmationSignal, sizeof(receivedConfirmationSignal));
//     if (receivedConfirmationSignal == 1) {
//       Serial.println("📥 RX2: Received NRF confirmation from TX.");
//     }
//   }

// if (timingSequenceStarted && rx1DataReceived) {
//   float d = measureDistance(); // Measure distance using RX2's ultrasonic sensor

//   // Check if an object is detected at RX2
//   if (d > 0 && d < 20.0) {
//     unsigned long rx2_detection_millis = millis(); // Record RX2's current millis() at final detection
//     Serial.println("RX2 Ultrasonic detected object.");

//     // Declare rx2SegmentDurationMillis outside so it's available below too
//   storedRx2SegmentDurationMillis = rx2_detection_millis - rx2_rx1_data_reception_millis;
//   Serial.printf("RX2 segment duration: %lu ms\n", storedRx2SegmentDurationMillis);
//       unsigned long split1_ms = storedTxSegmentDurationMillis + storedRx1SegmentDurationMillis;

//       // Split2 (TX_ULTRASONIC ➝ RX2_ULTRASONIC): Sum of TX's segment + RX1's segment + RX2's segment (Total time)
//       unsigned long split2_ms = split1_ms + storedRx2SegmentDurationMillis;


//       // --- Display Results ---
//       Serial.println("\n🏁 RX2: OBJECT DETECTED! Timing Results:");
//       Serial.printf("🔹 Start: 0.000 s\n"); // Displaying the conceptual start time
//       Serial.printf("🔹 Split1 (TX_ULTRASONIC ➝ RX1_ULTRASONIC): %.3f s\n", split1_ms / 1000.0);
//       Serial.printf("🔸 Split2 (TX_ULTRASONIC ➝ RX2_ULTRASONIC): %.3f s\n", split2_ms / 1000.0); // This is your total time

//       // Reset flags for the next timing run
//       timingSequenceStarted = false; // Reset to wait for a new web server trigger
//       rx1DataReceived = false;     // Reset to wait for new data from RX1
//       timerCompleted = true;
//       Serial.println("✅ RX2: Timing sequence complete. Waiting for next /start trigger or /reset.");
//       delay(300); // Cooldown to prevent immediate re-trigger
//     }
//   }
// }

// // --- Web Server Request Handlers ---
// // Handles requests to the /start endpoint
// void handleStart() {
//   int signal = 1; // Simple signal to send to TX

//   radio.stopListening(); // NRF must stop listening before sending
//   radio.flush_tx();      // 💡 Clear any stale transmit buffer
//   radio.openWritingPipe(NRF_START_SIGNAL_ADDRESS); // Open pipe to send START signal to TX

//   bool success = radio.write(&signal, sizeof(signal)); // Send the start signal via NRF
//   delay(10); // Short delay for NRF internal processing

//   radio.startListening(); // Switch NRF back to listening for TX's confirmation
//   radio.openReadingPipe(1, NRF_TX_TO_RX2_ADDRESS); // Re-open reading pipe for TX's data

//   if (success) {
//     timingSequenceStarted = true;
//     rx1DataReceived = false;
//     timerCompleted = false;
//     Serial.println("\n📡 RX2: Sent NRF START signal to TX. Activating RX2 ultrasonic monitor and waiting for RX1 data...");
//     server.send(200, "text/plain", "✅ Start signal sent to TX");
//   } else {
//     Serial.println("❌ RX2: Failed to send NRF START signal to TX. Check TX power and NRF address.");
//     server.send(500, "text/plain", "❌ Failed to send START signal to TX");
//   }
// }


// // Handles requests to the /reset endpoint from Flutter
// void handleReset() {
//   // --- Reset RX2's own state ---
//   timingSequenceStarted = false;
//   rx1DataReceived = false;
//   timerCompleted = false; // ✅ ensure it's reset

//   storedTxSegmentDurationMillis = 0;
//   storedRx1SegmentDurationMillis = 0;
//   storedRx2SegmentDurationMillis = 0;

//   rx2_rx1_data_reception_millis = 0;
//   Serial.println("\n🔄 RX2: Internal state reset.");

//   // --- Send NRF Reset Signal to TX ---
//   radio.stopListening(); // NRF must stop listening before sending
//   radio.openWritingPipe(NRF_RESET_SIGNAL_ADDRESS); // Open pipe to send RESET signal to TX
//   int resetSignal = 0; // Assuming 0 is the reset signal
//   bool nrf_sent = radio.write(&resetSignal, sizeof(resetSignal));
//   Serial.println(nrf_sent ? "📤 RX2: Sent NRF RESET signal to TX ✅" : "❌ RX2: Failed to send NRF RESET signal to TX");

//   // Resume NRF listening for RX2's confirmation from TX
//   radio.startListening();
//   radio.openReadingPipe(1, NRF_TX_TO_RX2_ADDRESS);


//   // --- Send ESP-NOW Reset Signal to RX1 ---
//   // Using a simple int value for reset via ESP-NOW to RX1
//   uint8_t resetValue = 0; // Assuming 0 is the reset signal for ESP-NOW
//   esp_now_send(rx1MAC, &resetValue, sizeof(resetValue)); // Send the reset signal to RX1
//   Serial.println("📤 RX2: Sent ESP-NOW RESET signal to RX1 ✅");

//   server.send(200, "text/plain", "✅ System Reset Initiated!"); // Send HTTP response to Flutter
// }

// void handleStatus() {
//    StaticJsonDocument<1024> doc;  // Increased size to hold both views

//   doc["timerStarted"] = timingSequenceStarted ? 1 : 0;
//   doc["timerStopped"] = timerStopped ? 1 : 0;

//   // Compute split1 from stored values
//   unsigned long split1 = storedTxSegmentDurationMillis + storedRx1SegmentDurationMillis;
//   unsigned long split2 = split1;

//   // If final detection occurred, include RX2 duration
//   if (timerCompleted && storedRx2SegmentDurationMillis > 0) {
//     split2 += storedRx2SegmentDurationMillis;
//   }

//   // Format JSON
//   json += "\"splits\":[" + String(split1 / 1000.0, 3) + "," + String(split2 / 1000.0, 3) + "]}";

//   server.send(200, "application/json", json);
// }



// // Handles requests to any undefined endpoints
// void handleNotFound() {
//   server.send(404, "text/plain", "404: Not Found");
// }

// // --- ESP-NOW Receive Callback Function ---
// // This function is automatically called when ESP-NOW data is received (from RX1)
// void onEspNowDataRecv(uint8_t* mac, uint8_t* data, uint8_t len) {
//   // Check if the received data length matches our expected structure from RX1
//   if (len == sizeof(Rx1ToRx2Data)) {
//     Rx1ToRx2Data dataFromRx1;
//     memcpy(&dataFromRx1, data, sizeof(dataFromRx1)); // Copy received data into our struct

//     storedTxSegmentDurationMillis = dataFromRx1.txSegmentDurationMillis;  // Store TX's duration
//     storedRx1SegmentDurationMillis = dataFromRx1.rx1SegmentDurationMillis; // Store RX1's duration
//     rx2_rx1_data_reception_millis = millis();                             // Store RX2's millis() at reception
//     rx1DataReceived = true; // Set flag to indicate RX1's data has arrived

//     Serial.printf("📥 RX2: Received RX1's data (TX Segment: %lu ms, RX1 Segment: %lu ms). Now monitoring for RX2 detection.\n",
//                    storedTxSegmentDurationMillis, storedRx1SegmentDurationMillis);
//   } else {
//     // If len is sizeof(int), it could be a reset command from another board (unlikely with this setup)
//     // or unexpected data. Log it.
//     Serial.print("RX2: Received ESP-NOW data of unexpected length: ");
//     Serial.println(len);
//   }
// }

// // --- Helper Function: Measures distance with the ultrasonic sensor ---
// float measureDistance() {
//   digitalWrite(TRIG_PIN, LOW);
//   delayMicroseconds(2);
//   digitalWrite(TRIG_PIN, HIGH);
//   delayMicroseconds(10);
//   digitalWrite(TRIG_PIN, LOW);
//   long duration = pulseIn(ECHO_PIN, HIGH, 8000); // PulseIn with 20ms timeout
//   if (duration == 0) return -1; // Return -1 if no echo
//   return duration * 0.034 / 2; // Calculate distance
// }
// This is a modified version of RX4, converted to work as RX2 (final receiver) in a 1 TX + 2 RX system.
// === RX2 FINAL RECEIVER (2-RX SYSTEM) ===
// ✅ RX2 FINAL RECEIVER CODE (converted from RX4)
// For 1 TX + 2 RX system only
// NO changes in architecture. Only removed unused peers and simplified data handling.

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <espnow.h>
#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <ArduinoJson.h>


#define TRIG_PIN D0
#define ECHO_PIN D8

#define NRF_CE_PIN D2
#define NRF_CSN_PIN D1

unsigned long rx2Segment = 0;
bool objectDetected = false;
bool rx1CrossedFlag = false;  
bool rx2GoalCompleted  = false;  
RF24 radio(NRF_CE_PIN, NRF_CSN_PIN);
const byte NRF_START_SIGNAL_ADDRESS[6] = "STRT1";
const byte NRF_TX_TO_RX_ADDRESS[6] = "TX2R4";
const byte NRF_RESET_SIGNAL_ADDRESS[6] = "RSTTX";

ESP8266WebServer server(80);
const char* ssid = "ESP_FINAL_TIMER";
const char* password = "12345678";

// -- ESP-NOW MAC (only RX1 peer required)
uint8_t rx1MAC[] = { 0xEC, 0x64, 0xC9, 0xCE, 0x0F, 0xDE };  // Your RX1 MAC

// -- Data Struct for RX1 ➝ RX2 communication
struct Rx1ToRx2Data {
  unsigned long txSegmentDurationMillis;
  unsigned long rx1SegmentDurationMillis;
};
Rx1ToRx2Data dataFromRx1;  // Time taken at RX2 (from receiving RX1 data to object detection)
unsigned long rx2_data_reception_millis = 0;

bool dataFromRx1Received = false;  // Becomes true when RX1 sends data
bool timerStopped = false;
// -- Global State --
bool timingSequenceStarted = false;
bool rxDataReceived = false;
unsigned long finalRx2Segment = 0;
Rx1ToRx2Data incomingData;

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  if (!radio.begin()) {
    Serial.println("NRF INIT FAIL");
    while (1)
      ;
  }
  radio.setPALevel(RF24_PA_LOW);
  radio.setDataRate(RF24_1MBPS);
  radio.openReadingPipe(1, NRF_TX_TO_RX_ADDRESS);
  radio.startListening();

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(ssid, password);
  Serial.println(WiFi.softAPIP());

  server.on("/start", handleStart);
  server.on("/reset", handleReset);
  server.on("/status", handleStatus);
  server.onNotFound([]() {
    server.send(404, "text/plain", "404 Not Found");
  });
  server.begin();

  if (esp_now_init() != 0) {
    Serial.println("ESP-NOW INIT FAIL");
    while (1)
      ;
  }
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_recv_cb(onEspNowDataRecv);
  esp_now_add_peer(rx1MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0);

  Serial.println("✅ RX2 Ready");
}

void loop() {
  server.handleClient();

  if (radio.available()) {
    int confirmation;
    radio.read(&confirmation, sizeof(confirmation));
    if (confirmation == 1) Serial.println("📥 NRF confirmation from TX");
  }

  if (timingSequenceStarted && rxDataReceived && !objectDetected) {
    float d = measureDistance();
    if (d > 0 && d < 20.0) {
      objectDetected = true;
      finalRx2Segment = millis() - rx2_data_reception_millis;
      rx2Segment = finalRx2Segment;
      //rx2Segment = millis() - rx2_data_reception_millis;


      unsigned long split1 = dataFromRx1.txSegmentDurationMillis;
      unsigned long split2 = split1 + dataFromRx1.rx1SegmentDurationMillis + rx2Segment;

      Serial.println("\n🏁 RX2: OBJECT DETECTED");
      Serial.printf("🔹 Split1 (TX→RX1): %.3f s\n", split1 / 1000.0);
      Serial.printf("🔹 Split2 (RX1→RX2): %.3f s\n", split2 / 1000.0);
      Serial.printf("🔸 Total Duration: %.3f s\n", split2 / 1000.0);


      timerStopped = true;
      dataFromRx1Received = false;
       rx2GoalCompleted  = true;  
      delay(500);
    }
  }
}

void handleStart() {
  int signal = 1;
  radio.stopListening();
  radio.openWritingPipe(NRF_START_SIGNAL_ADDRESS);
  bool success = radio.write(&signal, sizeof(signal));
  delay(10);
  radio.startListening();
  radio.openReadingPipe(1, NRF_TX_TO_RX_ADDRESS);

  if (success) {
    timingSequenceStarted = true;
    timerStopped = false;
    rxDataReceived = false;
    finalRx2Segment = 0;
    objectDetected = false;  // 🔁 Important: prevent repeated detections
    dataFromRx1Received = false;
    rx1CrossedFlag = false; 
    Serial.println("\n📡 START sent to TX. Waiting for RX1 data...");
    server.send(200, "text/plain", "✅ Start sent");
  } else {
    String errorMsg = "❌ Could not send start signal. Possible reasons:\n";
    errorMsg += "- TX (Transmitter) is not powered on\n";
    errorMsg += "- TX is out of range\n";
    errorMsg += "- Loose NRF24L01 connection\n";
    errorMsg += "- Radio interference nearby";

    Serial.println(errorMsg);
    server.send(500, "text/plain", errorMsg);
  }
}

void handleReset() {
  timingSequenceStarted = false;
  rxDataReceived = false;
  timerStopped = false;
  finalRx2Segment = 0;
  rx1CrossedFlag = false;
  rx2GoalCompleted  = false;
  Serial.println("\n🔄 RX2 Reset complete");
  server.send(200, "text/plain", "✅ Reset Done");
}

void handleStatus() {
  StaticJsonDocument<512> doc;
  doc["timerStarted"] = dataFromRx1Received ? 1 : 0;
  doc["timerStopped"] = timerStopped ? 1 : 0;

   doc["rx2GoalCompleted"] = rx2GoalCompleted  ? 1 : 0;       // 🟢 RX2 final goal crossed

  if (timerStopped) {
    JsonArray segmentArray = doc.createNestedArray("segmentSplits");
    JsonArray cumulativeArray = doc.createNestedArray("cumulativeSplits");

    unsigned long split1 = dataFromRx1.txSegmentDurationMillis;
    unsigned long split2 = split1 + dataFromRx1.rx1SegmentDurationMillis + rx2Segment;

    segmentArray.add(split1);      // Segment 1: fTX → RX1
    segmentArray.add(rx2Segment);  // Segment 2: RX2 alone

    cumulativeArray.add(split1);  // Cumulative till RX1
    cumulativeArray.add(split2);  // Cumulative till RX2

    doc["totalDurationMS"] = split2;
  } else {
    doc["message"] = "Timer is running or waiting to start.";
  }

  String jsonOutput;
  serializeJson(doc, jsonOutput);
  server.send(200, "application/json", jsonOutput);
}

void onEspNowDataRecv(uint8_t* mac, uint8_t* data, uint8_t len) {
  if (len == sizeof(Rx1ToRx2Data)) {
    memcpy(&dataFromRx1, data, sizeof(dataFromRx1));
    rxDataReceived = true;
    rx2_data_reception_millis = millis();
    
    rx1CrossedFlag = true; 
    
    Serial.println("📥 RX2: Received data from RX1");
  }
}

float measureDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 8000);
  if (duration == 0) return -1;
  return duration * 0.034 / 2;
}
