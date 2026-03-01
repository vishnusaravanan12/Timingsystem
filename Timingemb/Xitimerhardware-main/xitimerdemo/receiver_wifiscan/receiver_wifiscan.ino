// #include <SPI.h>
// #include <RF24.h>

// #define TRIG_PIN D0
// #define ECHO_PIN D8
// #define RESET_DELAY 3000

// RF24 radio(D2, D1); // CE, CSN
// const byte rxAddress[6] = "00002"; // RX listens on this address for RF24 (TX)
// const byte txResponseAddress[6] = "00001"; // RX sends response to TX via RF24

// const float distanceThreshold = 50.0; // Fixed default value
// bool txSignalReceivedAndProcessing = false;
// unsigned long startMillis = 0;
// bool timerStarted = false;
// bool sentToApp = false;
// unsigned long sentMillis = 0;

// // Struct to store latest data
// struct MeasurementData {
//   String receiverId;
//   float duration;
//   bool hasData;
// } latestData;

// void setup() {
//   Serial.begin(115200);
//   pinMode(TRIG_PIN, OUTPUT);
//   pinMode(ECHO_PIN, INPUT);
//   Serial.println("📏 Initialized with fixed distanceThreshold: 50 cm");

//   // Setup RF24 for TX communication
//   radio.begin();
//   radio.setPALevel(RF24_PA_LOW);
//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();
//   Serial.println("✅ NRF24L01 ready to receive from TX");
// }

// void loop() {
//   // State 1: Waiting for TX signal
//   if (!txSignalReceivedAndProcessing && radio.available()) {
//     int signal;
//     radio.read(&signal, sizeof(signal));
//     if (signal == 1) {
//       startMillis = millis();
//       timerStarted = true;
//       sentToApp = false;
//       txSignalReceivedAndProcessing = true;
//       Serial.println("🚀 TX signal (button press) received. Timer started.");
//     }
//   }

//   // State 2: Detect object and store data
//   if (txSignalReceivedAndProcessing && timerStarted && !sentToApp && detectObject()) {
//     unsigned long endMillis = millis();
//     float durationSec = (endMillis - startMillis) / 1000.0;

//     Serial.print("📏 Object detected! Duration: ");
//     Serial.println(durationSec, 3);

//     bool success = storeDataForApp(durationSec);

//     sentToApp = true;
//     sentMillis = millis();

//     if (success) {
//       Serial.println("📤 Data stored. Sending 'ready' ACK to TX...");
//       sendTxReadySignal(true);
//     } else {
//       Serial.println("⚠️ Failed to store data. Sending 'fail' ACK to TX...");
//       sendTxReadySignal(false);
//     }
//   }

//   // State 3: Reset after delay
//   if (sentToApp && (millis() - sentMillis > RESET_DELAY)) {
//     resetState();
//   }
// }

// bool detectObject() {
//   digitalWrite(TRIG_PIN, LOW);
//   delayMicroseconds(2);
//   digitalWrite(TRIG_PIN, HIGH);
//   delayMicroseconds(10);
//   digitalWrite(TRIG_PIN, LOW);

//   long duration = pulseIn(ECHO_PIN, HIGH, 20000);
//   float distance = duration * 0.034 / 2;
//   return (distance > 0 && distance <= distanceThreshold);
// }

// String getReceiverId() {
//   String mac = "D8:F1:5B:12:92:A8"; // Mock MAC
//   if (mac == "D8:F1:5B:12:92:A8") return "rx2";
//   if (mac == "D8:F1:5B:12:89:DA") return "rx1";
//   return "demo_rx";
// }

// bool storeDataForApp(float duration) {
//   latestData.receiverId = getReceiverId();
//   latestData.duration = duration;
//   latestData.hasData = true;
//   Serial.println("🧾 Data stored for app:");
//   Serial.println("  receiverId: " + latestData.receiverId);
//   Serial.println("  durationMS: " + String(latestData.duration));
//   return true;
// }

// void sendTxReadySignal(bool success) {
//   radio.stopListening();
//   radio.openWritingPipe(txResponseAddress);

//   int responseSignal = success ? 2 : 3;
//   Serial.print("Sending response to TX: ");
//   Serial.println(responseSignal);

//   bool writeSuccess = radio.write(&responseSignal, sizeof(responseSignal));

//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();

//   if (writeSuccess) {
//     Serial.println("✅ Sent response signal to TX successfully.");
//   } else {
//     Serial.println("❌ Failed to send response signal to TX.");
//   }
// }

// void resetState() {
//   Serial.println("🔄 Resetting state for next run...");
//   startMillis = 0;
//   timerStarted = false;
//   sentToApp = false;
//   sentMillis = 0;
//   txSignalReceivedAndProcessing = false;
//   latestData.hasData = false;
// }// ===================== RX CODE (ESP8266 with NRF24L01 + Ultrasonic + WiFi) =====================#include <SPI.h>
// #include <RF24.h>
// #include <ESP8266WiFi.h>
// #include <ESP8266WebServer.h>

// #define TRIG_PIN D0
// #define ECHO_PIN D8
// #define RESET_DELAY 3000

// RF24 radio(D2, D1); // CE, CSN
// const byte rxAddress[6] = "00002";             // RX listens to this from TX
// const byte txResponseAddress[6] = "00001";     // RX sends signals to this for TX

// const char* ssid = "ESP_RX_TIMER";
// const char* password = "12345678";
// ESP8266WebServer server(80);

// const float distanceThreshold = 50.0;
// bool txSignalReceivedAndProcessing = false;
// unsigned long startMillis = 0;
// bool timerStarted = false;
// bool sentToApp = false;
// unsigned long sentMillis = 0;
// bool startRequested = false;

// struct MeasurementData {
//   String receiverId;
//   float duration;
//   unsigned long start;
//   unsigned long split1;
//   bool hasData;
// } latestData;

// void setup() {
//   Serial.begin(115200);
//   pinMode(TRIG_PIN, OUTPUT);
//   pinMode(ECHO_PIN, INPUT);

//   WiFi.softAP(ssid, password);
//   Serial.print("SoftAP IP: ");
//   Serial.println(WiFi.softAPIP());

//   server.on("/start", HTTP_GET, handleStartRequest);
//   server.on("/data", HTTP_GET, handleDataRequest);
//   server.on("/status", HTTP_GET, handleStatusRequest);  // 👈 Add this

//   server.begin();

//   radio.begin();
//   radio.setPALevel(RF24_PA_LOW);
//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();
//   Serial.println("✅ NRF24L01 ready to receive from TX");
// }

// void loop() {
//   server.handleClient();

//   if (startRequested && !txSignalReceivedAndProcessing) {
//     startRequested = false;
//     notifyTxReady();
//     Serial.println("✅ RX is ready. Waiting for TX start signal...");
//   }

//   if (!txSignalReceivedAndProcessing && radio.available()) {
//     int signal;
//     radio.read(&signal, sizeof(signal));
//     if (signal == 1) {
//       startMillis = millis();
//       timerStarted = true;
//       sentToApp = false;
//       txSignalReceivedAndProcessing = true;
//       Serial.println("🚀 TX signal received. Timer started.");
//     }
//   }

//   if (txSignalReceivedAndProcessing && timerStarted && !sentToApp && detectObject()) {
//     unsigned long endMillis = millis();
//     float durationSec = (endMillis - startMillis) / 1000.0;

//     Serial.print("📏 Object detected! Duration: ");
//     Serial.println(durationSec, 3);

//     bool success = storeDataForApp(durationSec);
//     sentToApp = true;
//     sentMillis = millis();

//     sendTxReadySignal(success);
//   }

//   if (sentToApp && (millis() - sentMillis > RESET_DELAY)) {
//     resetState();
//   }
// }

// void handleStartRequest() {
//   if (!txSignalReceivedAndProcessing) {
//     startRequested = true;
//     server.send(200, "text/plain", "RX Ready to receive start signal from TX");
//   } else {
//     server.send(409, "text/plain", "Timer already running");
//   }
// }

// void handleDataRequest() {
//   String jsonResponse;
//   if (latestData.hasData) {
//     jsonResponse = "{";
//     jsonResponse += "\"receiverId\":\"" + latestData.receiverId + "\",";
//     jsonResponse += "\"start\":" + String(latestData.start) + ",";
//     jsonResponse += "\"split1\":" + String(latestData.split1) + ",";
//     jsonResponse += "\"duration\":" + String(latestData.duration, 3);
//     jsonResponse += "}";
//   } else {
//     jsonResponse = "{\"error\":\"No data available\"}";
//   }
//   server.send(200, "application/json", jsonResponse);
// }

// void handleStatusRequest() {
//   String jsonResponse = "{";
//   jsonResponse += "\"timerStarted\":" + String(timerStarted ? "true" : "false") + ",";
//   jsonResponse += "\"timerStopped\":" + String((timerStarted && sentToApp) ? "true" : "false") + ",";
//   jsonResponse += "\"duration\":" + String(latestData.duration, 3);
//   jsonResponse += "}";
//   server.send(200, "application/json", jsonResponse);
// }

// bool detectObject() {
//   digitalWrite(TRIG_PIN, LOW);
//   delayMicroseconds(2);
//   digitalWrite(TRIG_PIN, HIGH);
//   delayMicroseconds(10);
//   digitalWrite(TRIG_PIN, LOW);
//   long duration = pulseIn(ECHO_PIN, HIGH, 20000);
//   float distance = duration * 0.034 / 2;
//   return (distance > 0 && distance <= distanceThreshold);
// }

// String getReceiverId() {
//   String mac = WiFi.macAddress();
//   if (mac == "D8:F1:5B:12:92:A8") return "rx2";
//   if (mac == "D8:F1:5B:12:89:DA") return "rx1";
//   return "demo_rx";
// }


// bool storeDataForApp(float duration) {
//   latestData.receiverId = getReceiverId();
//   latestData.duration = duration;
//   latestData.start = startMillis;
//   latestData.split1 = millis();
//   latestData.hasData = true;
//   return true;
// }

// void notifyTxReady() {
//   radio.stopListening();
//   radio.openWritingPipe(txResponseAddress);
//   int readySignal = 100;
//   radio.write(&readySignal, sizeof(readySignal));
//   Serial.println("📡 Sent 'ready' signal to TX");
//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();
// }

// void sendTxReadySignal(bool success) {
//   radio.stopListening();
//   radio.openWritingPipe(txResponseAddress);
//   int responseSignal = success ? 2 : 3;
//   radio.write(&responseSignal, sizeof(responseSignal));
//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();
// }

// void resetState() {
//   Serial.println("🔄 Resetting state for next run...");
//   startMillis = 0;
//   timerStarted = false;
//   sentToApp = false;
//   sentMillis = 0;
//   txSignalReceivedAndProcessing = false;
//   latestData.hasData = false;
// }

// #include <SPI.h>
// #include <RF24.h>
// #include <ESP8266WiFi.h>
// #include <ESP8266WebServer.h>

// #define TRIG_PIN D0
// #define ECHO_PIN D8
// #define RESET_DELAY 3000

// RF24 radio(D2, D1); // CE, CSN
// const byte rxAddress[6] = "00002";             // RX listens to this from TX
// const byte txResponseAddress[6] = "00001";     // RX sends signals to this for TX

// const char* ssid = "ESP_RX_TIMER";
// const char* password = "12345678";
// ESP8266WebServer server(80);

// const float distanceThreshold = 50.0;
// bool txSignalReceivedAndProcessing = false;
// unsigned long startMillis = 0;
// bool timerStarted = false;
// bool sentToApp = false;
// unsigned long sentMillis = 0;
// bool startRequested = false;

// struct MeasurementData {
//   String receiverId;
//   float duration;
//   unsigned long start;
//   unsigned long split1;
//   bool hasData;
// } latestData;

// void setup() {
//   Serial.begin(115200);
//   pinMode(TRIG_PIN, OUTPUT);
//   pinMode(ECHO_PIN, INPUT);

//   WiFi.softAP(ssid, password);
//   Serial.print("SoftAP IP: ");
//   Serial.println(WiFi.softAPIP());

//   server.on("/start", HTTP_GET, handleStartRequest);
//   server.on("/data", HTTP_GET, handleDataRequest);
//   server.on("/status", HTTP_GET, handleStatusRequest);  // 👈 Add this

//   server.begin();

//   radio.begin();
//   radio.setPALevel(RF24_PA_LOW);
//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();
//   Serial.println("✅ NRF24L01 ready to receive from TX");
// }

// void loop() {
//   server.handleClient();

//   if (startRequested && !txSignalReceivedAndProcessing) {
//     startRequested = false;
//     notifyTxReady();
//     Serial.println("RX is ready. Waiting for TX start signal...");
//   }



//   if (txSignalReceivedAndProcessing && timerStarted && !sentToApp && detectObject()) {
//     unsigned long endMillis = millis();
//     float durationSec = (endMillis - startMillis) / 1000.0;

//     Serial.print("Object detected! Duration: ");
//     Serial.println(durationSec, 3);

//     bool success = storeDataForApp(durationSec);
//     sentToApp = true;
//     sentMillis = millis();

//     sendTxReadySignal(success);
//   }

//   if (sentToApp && (millis() - sentMillis > RESET_DELAY)) {
//     resetState();
//   }
// }

// void handleStartRequest() {
//   if (!txSignalReceivedAndProcessing) {
//     startRequested = true;
//     server.send(200, "text/plain", "RX Ready to receive start signal from TX");
//   } else {
//     server.send(409, "text/plain", "Timer already running");
//   }
// }

// void handleDataRequest() {
//   String jsonResponse;
//   if (latestData.hasData) {
//     jsonResponse = "{";
//     jsonResponse += "\"receiverId\":\"" + latestData.receiverId + "\",";
//     jsonResponse += "\"start\":" + String(latestData.start) + ",";
//     jsonResponse += "\"split1\":" + String(latestData.split1) + ",";
//     jsonResponse += "\"duration\":" + String(latestData.duration, 3);
//     jsonResponse += "}";
//   } else {
//     jsonResponse = "{\"error\":\"No data available\"}";
//   }
//   server.send(200, "application/json", jsonResponse);
// }

// void handleStatusRequest() {
//   String jsonResponse = "{";
//   jsonResponse += "\"timerStarted\":" + String(timerStarted ? "true" : "false") + ",";
//   jsonResponse += "\"timerStopped\":" + String((timerStarted && sentToApp) ? "true" : "false") + ",";
//   jsonResponse += "\"duration\":" + String(latestData.duration, 3);
//   jsonResponse += "}";
//   server.send(200, "application/json", jsonResponse);
// }

// bool detectObject() {
//   digitalWrite(TRIG_PIN, LOW);
//   delayMicroseconds(2);
//   digitalWrite(TRIG_PIN, HIGH);
//   delayMicroseconds(10);
//   digitalWrite(TRIG_PIN, LOW);
//   long duration = pulseIn(ECHO_PIN, HIGH, 20000);
//   float distance = duration * 0.034 / 2;
//   return (distance > 0 && distance <= distanceThreshold);
// }

// String getReceiverId() {
//   String mac = WiFi.macAddress();
//   if (mac == "D8:F1:5B:12:92:A8") return "rx2";
//   if (mac == "D8:F1:5B:12:89:DA") return "rx1";
//   return "demo_rx";
// }

// bool storeDataForApp(float duration) {
//   latestData.receiverId = getReceiverId();
//   latestData.duration = duration;
//   latestData.start = startMillis;
//   latestData.split1 = millis();
//   latestData.hasData = true;
//   return true;
// }

// void notifyTxReady() {
//   radio.stopListening();
//   radio.openWritingPipe(txResponseAddress);
//   int readySignal = 100;
//   radio.write(&readySignal, sizeof(readySignal));
//   Serial.println("Sent 'ready' signal to TX");
//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();
// }

// void sendTxReadySignal(bool success) {
//   radio.stopListening();
//   radio.openWritingPipe(txResponseAddress);
//   int responseSignal = success ? 2 : 3;
//   radio.write(&responseSignal, sizeof(responseSignal));
//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();
// }

// void resetState() {
//   Serial.println("🔄 Resetting state for next run...");
//   startMillis = 0;
//   timerStarted = false;
//   sentToApp = false;
//   sentMillis = 0;
//   txSignalReceivedAndProcessing = false;
//   latestData.hasData = false;
// }
#include <SPI.h>
#include <RF24.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

#define TRIG_PIN D0
#define ECHO_PIN D8
#define RESET_DELAY 3000

RF24 radio(D2, D1); // CE, CSN
const byte rxAddress[6] = "00002";             // RX listens to this from TX
const byte txResponseAddress[6] = "00001";     // RX sends signals to this for TX

const char* ssid = "ESP_RX_TIMER";
const char* password = "12345678";
ESP8266WebServer server(80);

const float distanceThreshold = 20.0;
bool txSignalReceivedAndProcessing = false;
unsigned long startMillis = 0;
bool timerStarted = false;
bool sentToApp = false;
unsigned long sentMillis = 0;
bool startRequested = false;

struct MeasurementData {
  String receiverId;
  float duration;
  unsigned long start;
  unsigned long split1;
  bool hasData;
} latestData;

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  WiFi.softAP(ssid, password);
  Serial.print("SoftAP IP: ");
  Serial.println(WiFi.softAPIP());

  server.on("/start", HTTP_GET, handleStartRequest);
  server.on("/data", HTTP_GET, handleDataRequest);
  server.on("/status", HTTP_GET, handleStatusRequest);
  server.begin();

  radio.begin();
  radio.setPALevel(RF24_PA_LOW);
  radio.openReadingPipe(0, rxAddress);
  radio.startListening();
  Serial.println("✅ NRF24L01 ready to receive from TX");
}

void loop() {
  server.handleClient();

  // ✅ Listen for signal from TX
  if (radio.available() && !txSignalReceivedAndProcessing) {
    int receivedSignal;
    radio.read(&receivedSignal, sizeof(receivedSignal));
    if (receivedSignal == 1) {
      txSignalReceivedAndProcessing = true;
      startMillis = millis();
      timerStarted = true;
      Serial.println("⏱️ TX signal received. Timer started.");
    }
  }

  if (startRequested && !txSignalReceivedAndProcessing) {
    startRequested = false;
    notifyTxReady();
    Serial.println("RX is ready. Waiting for TX start signal...");
  }

  if (txSignalReceivedAndProcessing && timerStarted && !sentToApp && detectObject()) {
    unsigned long endMillis = millis();
    float durationSec = (endMillis - startMillis) / 1000.0;

    Serial.print("✅ Object detected! Duration: ");
    Serial.println(durationSec, 3);

    bool success = storeDataForApp(durationSec);
    sentToApp = true;
    sentMillis = millis();

    sendTxReadySignal(success);
  }

  if (sentToApp && (millis() - sentMillis > RESET_DELAY)) {
    resetState();
  }
}

void handleStartRequest() {
  if (!txSignalReceivedAndProcessing) {
    startRequested = true;
    server.send(200, "text/plain", "RX Ready to receive start signal from TX");
  } else {
    server.send(409, "text/plain", "Timer already running");
  }
}

void handleDataRequest() {
  String jsonResponse;
  if (latestData.hasData) {
    jsonResponse = "{";
    jsonResponse += "\"receiverId\":\"" + latestData.receiverId + "\",";
    jsonResponse += "\"start\":" + String(latestData.start) + ",";
    jsonResponse += "\"split1\":" + String(latestData.split1) + ",";
    jsonResponse += "\"duration\":" + String(latestData.duration, 3);
    jsonResponse += "}";
  } else {
    jsonResponse = "{\"error\":\"No data available\"}";
  }
  server.send(200, "application/json", jsonResponse);
}

void handleStatusRequest() {
  String jsonResponse = "{";
  jsonResponse += "\"timerStarted\":" + String(timerStarted ? "true" : "false") + ",";
  jsonResponse += "\"timerStopped\":" + String((timerStarted && sentToApp) ? "true" : "false") + ",";
  jsonResponse += "\"duration\":" + String(latestData.duration, 3);
  jsonResponse += "}";
  server.send(200, "application/json", jsonResponse);
}

bool detectObject() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 20000);
  float distance = duration * 0.034 / 2;
  return (distance > 0 && distance <= distanceThreshold);
}

String getReceiverId() {
  String mac = WiFi.macAddress();
  if (mac == "D8:F1:5B:12:92:A8") return "rx2";
  if (mac == "D8:F1:5B:12:89:DA") return "rx1";
  return "demo_rx";
}

bool storeDataForApp(float duration) {
  latestData.receiverId = getReceiverId();
  latestData.duration = duration;
  latestData.start = startMillis;
  latestData.split1 = millis();
  latestData.hasData = true;
  return true;
}

void notifyTxReady() {
  radio.stopListening();
  radio.openWritingPipe(txResponseAddress);
  int readySignal = 100;
  radio.write(&readySignal, sizeof(readySignal));
  Serial.println("Sent 'ready' signal to TX");
  radio.openReadingPipe(0, rxAddress);
  radio.startListening();
}

void sendTxReadySignal(bool success) {
  radio.stopListening();
  radio.openWritingPipe(txResponseAddress);
  int responseSignal = success ? 2 : 3;
  radio.write(&responseSignal, sizeof(responseSignal));
  radio.openReadingPipe(0, rxAddress);
  radio.startListening();
}

void resetState() {
  Serial.println("🔄 Resetting state for next run...");
  startMillis = 0;
  timerStarted = false;
  sentToApp = false;
  sentMillis = 0;
  txSignalReceivedAndProcessing = false;
  latestData.hasData = false;
}
