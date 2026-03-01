#include <ESP8266WiFi.h>
#include <espnow.h>

// --- Pin definitions ---
#define TRIG_PIN D0
#define ECHO_PIN D8

// --- RX MAC address (replace with your RX device MAC) ---
uint8_t rxMac[] = {0xEC, 0x64, 0xC9, 0xCE, 0x0F, 0x20}; // Example MAC, change to your RX MAC

// --- States ---
enum TxState {
  WAITING_FOR_READY,
  IDLE,
  WAITING_FOR_RX_ACK
};

TxState currentState = WAITING_FOR_READY;

// --- Variables ---
unsigned long lastMeasurement = 0;
bool objectDetectedLast = false;
const float DETECTION_THRESHOLD_CM = 20.0;
const unsigned long MEASUREMENT_INTERVAL = 100;

// --- Flags ---
volatile bool ackReceived = false;
volatile int ackValue = 0;

// --- Callbacks ---
void OnDataSent(uint8_t *mac_addr, uint8_t sendStatus) {
  if (sendStatus == 0) {
    Serial.println("📤 Sent successfully");
  } else {
    Serial.println("❌ Send failed");
  }
}

void OnDataRecv(uint8_t *mac_addr, uint8_t *incomingData, uint8_t len) {
  if (len == sizeof(int)) {
    memcpy((void*)&ackValue, (const void*)incomingData, sizeof(int));


    ackReceived = true;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // Init WiFi
  WiFi.mode(WIFI_STA);
  Serial.println("🔌 WiFi STA mode started");

  // Init ESP-NOW
  if (esp_now_init() != 0) {
    Serial.println("❌ ESP-NOW init failed");
    while (true);
  }
  Serial.println("✅ ESP-NOW init success");

  // Register callbacks
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_send_cb(OnDataSent);
  esp_now_register_recv_cb(OnDataRecv);

  // Add RX peer
  if (esp_now_add_peer(rxMac, ESP_NOW_ROLE_COMBO, 1, NULL, 0) != 0) {
    Serial.println("❌ Failed to add peer");
    while (true);
  }
  Serial.println("🕹️ TX Ready. Waiting for RX 'ready' signal...");
}

void loop() {
  switch (currentState) {
    case WAITING_FOR_READY:
      if (ackReceived) {
        ackReceived = false;
        if (ackValue == 100) { // RX ready
          Serial.println("🟢 RX is ready! Switching to object detection mode.");
          currentState = IDLE;
        }
      }
      break;

    case IDLE:
      if (millis() - lastMeasurement > MEASUREMENT_INTERVAL) {
        lastMeasurement = millis();
        float dist = measureDistance();
        bool detected = (dist > 0 && dist <= DETECTION_THRESHOLD_CM);

        if (detected && !objectDetectedLast) {
          objectDetectedLast = true;
          int signal = 1;
          esp_now_send(rxMac, (uint8_t *)&signal, sizeof(signal));
          Serial.println("📤 Object detected. Sent start signal (1) to RX.");
          currentState = WAITING_FOR_RX_ACK;
        } else if (!detected && objectDetectedLast) {
          objectDetectedLast = false;
        }
      }
      break;

    case WAITING_FOR_RX_ACK:
      if (ackReceived) {
        ackReceived = false;
        if (ackValue == 2) {
          Serial.println("✅ RX confirmed success. Returning to WAITING_FOR_READY.");
        } else if (ackValue == 3) {
          Serial.println("⚠️ RX failed to store data.");
        }
        currentState = WAITING_FOR_READY;
      }
      break;
  }
}

float measureDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 20000);
  return duration * 0.034 / 2;
}
