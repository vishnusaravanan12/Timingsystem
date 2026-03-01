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

// const float distanceThreshold = 20.0;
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
//   server.on("/status", HTTP_GET, handleStatusRequest);
//   server.begin();

//   radio.begin();
//   radio.setPALevel(RF24_PA_LOW);
//   radio.openReadingPipe(0, rxAddress);
//   radio.startListening();
//   Serial.println("✅ NRF24L01 ready to receive from TX");
// }

// void loop() {
//   server.handleClient();

//   // ✅ Listen for signal from TX
//   if (radio.available() && !txSignalReceivedAndProcessing) {
//     int receivedSignal;
//     radio.read(&receivedSignal, sizeof(receivedSignal));
//     if (receivedSignal == 1) {
//       txSignalReceivedAndProcessing = true;
//       startMillis = millis();
//       timerStarted = true;
//       Serial.println("⏱️ TX signal received. Timer started.");
//     }
//   }

//   if (startRequested && !txSignalReceivedAndProcessing) {
//     startRequested = false;
//     notifyTxReady();
//     Serial.println("RX is ready. Waiting for TX start signal...");
//   }

//   if (txSignalReceivedAndProcessing && timerStarted && !sentToApp && detectObject()) {
//     unsigned long endMillis = millis();
//     float durationSec = (endMillis - startMillis) / 1000.0;

//     Serial.print("✅ Object detected! Duration: ");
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
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <espnow.h>

#define TRIG_PIN D0
#define ECHO_PIN D8
#define RESET_DELAY 3000

const char *ssid = "ESP_RX_TIMER";
const char *password = "12345678";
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

// --- TX MAC address (replace with your TX MAC) ---
uint8_t txMac[] = { 0xEC, 0x64, 0xC9, 0xCD, 0xFA, 0x6E };  // example

// --- ESP-NOW callbacks ---
volatile int receivedSignal = 0;
volatile bool newSignal = false;

void OnDataRecv(uint8_t *mac, uint8_t *incomingData, uint8_t len) {
  if (len == sizeof(int)) {
    memcpy((void *)&receivedSignal, (const void *)incomingData, sizeof(int));

    newSignal = true;
  }
}

void OnDataSent(uint8_t *mac, uint8_t sendStatus) {
  if (sendStatus == 0) {
    Serial.println("📤 ESP-NOW message sent ok");
  } else {
    Serial.println("❌ ESP-NOW send failed");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  WiFi.mode(WIFI_AP_STA);
  // WiFi AP for webserver
  WiFi.softAP(ssid, password);
  Serial.print("SoftAP IP: ");
  Serial.println(WiFi.softAPIP());

  server.on("/start", HTTP_GET, handleStartRequest);
  server.on("/data", HTTP_GET, handleDataRequest);
  server.on("/status", HTTP_GET, handleStatusRequest);
  server.begin();

  if (esp_now_init() != 0) {
    Serial.println("❌ ESP-NOW init failed");
    while (true)
      ;
  }
  Serial.println("✅ ESP-NOW ready");

  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_recv_cb(OnDataRecv);
  esp_now_register_send_cb(OnDataSent);

  if (esp_now_add_peer(txMac, ESP_NOW_ROLE_COMBO, 1, NULL, 0) != 0) {
    Serial.println("❌ Failed to add TX peer");
    while (true)
      ;
  }

  Serial.println("RX ready, waiting for TX...");
}

void loop() {
  server.handleClient();

  // ✅ Listen for signal from TX
  if (newSignal && !txSignalReceivedAndProcessing) {
    newSignal = false;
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
  int readySignal = 100;
  esp_now_send(txMac, (uint8_t *)&readySignal, sizeof(readySignal));
  Serial.println("📡 Sent 'ready' signal to TX");
}

void sendTxReadySignal(bool success) {
  int responseSignal = success ? 2 : 3;
  esp_now_send(txMac, (uint8_t *)&responseSignal, sizeof(responseSignal));
  Serial.println(success ? "📡 Sent success (2) to TX" : "📡 Sent fail (3) to TX");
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
