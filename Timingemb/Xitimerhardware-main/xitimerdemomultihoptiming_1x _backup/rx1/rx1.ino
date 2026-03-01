#include <ESP8266WiFi.h>
#include <espnow.h>
#include <SPI.h> // Included as a common library, not specifically for NRF here

// --- Pin Definitions ---
#define TRIG_PIN D0 // GPIO16 (D0 on NodeMCU)
#define ECHO_PIN D8 // GPIO15 (D8 on NodeMCU, requires 10k pull-down if used as output during boot)

// --- ESP-NOW MAC Addresses ---
uint8_t rx2MAC[] = {0xD8, 0xF1, 0x5B, 0x12, 0x92, 0xA8}; // Example MAC, update with your RX2's MAC

// --- Data Structs ---
// Data structure for receiving TX's segment duration
struct TxToRx1Data {
  unsigned long txSegmentDurationMillis; // Time from TX receiving START to TX detecting object
};

// Data structure for sending data from RX1 to RX2
struct Rx1ToRx2Data {
  unsigned long txSegmentDurationMillis;    // TX's calculated segment duration
  unsigned long rx1SegmentDurationMillis;   // RX1's calculated segment duration
};

// --- Global State Variables ---
bool txDataReceived = false; // Controls when RX1's ultrasonic monitoring is active
bool rx1DataSent = false;    // Tracks if RX1 has already sent its data for the current sequence
unsigned long storedTxSegmentDurationMillis = 0; // Stores the segment duration received from TX
unsigned long rx1_tx_data_reception_millis; // RX1's millis() when it received TX's data

// --- Function Prototypes ---
void OnDataRecv(uint8_t *mac, uint8_t *incomingData, uint8_t len); // ESP-NOW receive callback
float measureDistance(); // Forward declaration for the distance measurement function

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // --- ESP-NOW Setup ---
  WiFi.mode(WIFI_STA); // Set WiFi to Station mode for ESP-NOW
  if (esp_now_init() != 0) {
    Serial.println("❌ RX1 ESP-NOW Init Failed!");
    return; // Return if ESP-NOW fails to initialize
  }
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO); // RX1 acts as combo (slave to TX, controller to RX2)
  esp_now_register_recv_cb(OnDataRecv);     // Register the callback function for received ESP-NOW data

  // Add RX2 as a peer to send ESP-NOW data to it
  if (esp_now_add_peer(rx2MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0) != 0) { // Channel 1, no encryption
    Serial.println("❌ Failed to add RX2 as ESP-NOW peer");
  } else {
    Serial.println("✅ RX2 added as ESP-NOW peer");
  }

  Serial.println("✅ RX1 Ready. Waiting for ESP-NOW data from TX or RESET from RX2.");
}

void loop() {
  // This block runs only if TX's data has been received and RX1 hasn't processed its part yet
  if (txDataReceived && !rx1DataSent) {
    float d = measureDistance(); // Measure distance

    // Check if an object is detected (within a reasonable range)
    if (d > 0 && d < 20.0) {
      unsigned long rx1_detection_millis = millis(); // Record RX1's current millis() at detection

      // Calculate RX1's segment duration (from TX data reception to RX1 detection)
      unsigned long rx1SegmentDurationMillis = rx1_detection_millis - rx1_tx_data_reception_millis;
      Serial.printf("RX1 Ultrasonic detected object. RX1 segment duration: %lu ms\n", rx1SegmentDurationMillis);

      // Populate data structure to send to RX2
      Rx1ToRx2Data dataToRx2;
      dataToRx2.txSegmentDurationMillis = storedTxSegmentDurationMillis; // The duration from TX
      dataToRx2.rx1SegmentDurationMillis = rx1SegmentDurationMillis;   // RX1's own calculated duration

      // Send data to RX2 via ESP-NOW
      esp_now_send(rx2MAC, (uint8_t *)&dataToRx2, sizeof(dataToRx2));
      Serial.println("📤 RX1: Sending segment durations to RX2 (ESP-NOW) ✅");

      rx1DataSent = true; // Flag that data has been sent for this sequence
      Serial.println("✅ RX1 sequence complete. Resetting for next TX signal or RESET command.");
      delay(500); // Cooldown to prevent immediate re-trigger
    }
  }
}

// --- ESP-NOW Receive Callback Function ---
// This function is automatically called when ESP-NOW data is received
void OnDataRecv(uint8_t *mac, uint8_t *incomingData, uint8_t len) {
  // Check if it's a reset signal from RX2
  if (len == sizeof(int)) { // Check if it's a simple integer (e.g., reset command)
    int receivedValue;
    memcpy(&receivedValue, incomingData, sizeof(receivedValue));
    if (receivedValue == 0) { // Assuming 0 indicates a reset command
      txDataReceived = false; // Reset the flags
      rx1DataSent = false;
      storedTxSegmentDurationMillis = 0; // Clear stored duration
      rx1_tx_data_reception_millis = 0; // Clear stored reception time
      Serial.println("\n🔄 RX1 received ESP-NOW RESET signal from RX2. Resetting state.");
      return; // Handled reset, exit callback
    }

  }
  
  // If not a reset, then it should be data from TX
  if (len == sizeof(TxToRx1Data)) {
    TxToRx1Data dataFromTx;

    memcpy(&dataFromTx, incomingData, sizeof(dataFromTx)); // Copy received data into our struct

    storedTxSegmentDurationMillis = dataFromTx.txSegmentDurationMillis; // Store TX's segment duration
    rx1_tx_data_reception_millis = millis(); // Record RX1's current millis() when it received TX's data
    txDataReceived = true; // Set flag to activate RX1's ultrasonic monitoring
    rx1DataSent = false;   // Reset the 'sent' flag for a new sequence

    Serial.printf("\n✅ RX1: Received TX's segment duration: %lu ms. Activating RX1 ultrasonic monitor.\n", storedTxSegmentDurationMillis);
  } else {
    Serial.print("RX1: Received ESP-NOW data of unexpected length: ");
    Serial.println(len);
  }
}

// --- Helper Function: Measures distance with the ultrasonic sensor ---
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