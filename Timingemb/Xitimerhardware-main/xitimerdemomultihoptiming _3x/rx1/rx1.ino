#include <ESP8266WiFi.h>
#include <espnow.h>

// --- Pin Definitions ---
#define TRIG_PIN D0 // GPIO16 (D0 on NodeMCU)
#define ECHO_PIN D8 // GPIO15 (D8 on NodeMCU)

// --- ESP-NOW MAC Addresses ---
// IMPORTANT: Replace with your actual TX, RX2, and RX4 MAC Addresses!
uint8_t txMAC[] =  {0xEC, 0x64, 0xC9, 0xCD, 0xF2, 0x4E}; // Placeholder for TX's MAC Address
uint8_t rx2MAC[] = {0xEC, 0x64, 0xC9, 0xCD, 0xFA, 0x6E};  // Placeholder for RX2's MAC Address
uint8_t rx4MAC[] = {0xD8, 0xF1, 0x5B, 0x12, 0x92, 0xA8}; // Placeholder for RX4's MAC Address (for reset)

// Common struct definition for all ESP modules in this scenario.
#define MAX_MEASURED_SEGMENTS 5 // For TX, RX1, RX2, RX3, RX4 (total 5 segments)

struct TimingData {
  unsigned long segmentDurations[MAX_MEASURED_SEGMENTS]; // Stores durations of each segment
  int currentSegmentCount; // How many segments are currently populated
  bool resetSignal; // True if this data packet is a reset command
};

// A simple struct for explicit reset signal on ESP-NOW (sent from Final RX to all intermediates)
struct ResetCommand {
  int command; // 0 for reset
};

// --- Global State Variables ---
bool dataReceivedFromPreviousHop = false; // Flag if valid TimingData received from TX
bool dataSentToNextHop = false;           // Flag if RX1 has sent its data for current sequence
TimingData currentTimingData;             // Stores the received and updated timing data
unsigned long rx1_data_reception_millis;  // RX1's millis() when it received data

// --- Function Prototypes ---
void OnDataRecv(uint8_t *mac, uint8_t *incomingData, uint8_t len);
float measureDistance();

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // --- ESP-NOW Setup ---
  WiFi.mode(WIFI_STA); 
  if (esp_now_init() != 0) {
    Serial.println("❌ RX1 ESP-NOW Init Failed!");
    return;
  }
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO); // RX1 acts as combo (slave to TX, controller to RX2/RX4)
  esp_now_register_recv_cb(OnDataRecv);

  // Add peers: TX (to receive from), RX2 (to send to), RX4 (to receive reset from)
  if (esp_now_add_peer(txMAC, ESP_NOW_ROLE_CONTROLLER, 1, NULL, 0) != 0) { // Channel 1, no encryption
    Serial.println("❌ Failed to add TX as ESP-NOW peer");
  }
  if (esp_now_add_peer(rx2MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0) != 0) { 
    Serial.println("❌ Failed to add RX2 as ESP-NOW peer");
  }
  if (esp_now_add_peer(rx4MAC, ESP_NOW_ROLE_CONTROLLER, 1, NULL, 0) != 0) { 
    Serial.println("❌ Failed to add RX4 (Final) as ESP-NOW peer for reset");
  }

  Serial.println("✅ RX1 Ready. Waiting for ESP-NOW data from TX or RESET from RX4.");

  Serial.printf("RX1  MAC Address:");
  Serial.println(WiFi.macAddress());
  Serial.printf("Rx1 sizeof(TimingData):");
  Serial.print(sizeof(TimingData));
}

void loop() {
  // This block runs only if data from previous hop has been received and RX1 hasn't processed its part yet
  if (dataReceivedFromPreviousHop && !dataSentToNextHop) {
    float d = measureDistance();
    if (d > 0 && d < 20.0) {
      unsigned long rx1_detection_millis = millis();
      unsigned long rx1SegmentDurationMillis = rx1_detection_millis - rx1_data_reception_millis;
      Serial.printf("RX1 Ultrasonic detected object. RX1 segment duration: %lu ms\n", rx1SegmentDurationMillis);
      Serial.printf("📍 RX1 Split1: TX ➝ RX1 = %.3f s\n", rx1SegmentDurationMillis / 1000.0);

      // Update and send TimingData to RX2
      currentTimingData.segmentDurations[currentTimingData.currentSegmentCount] = rx1SegmentDurationMillis;
      currentTimingData.currentSegmentCount++;
      currentTimingData.resetSignal = false; // Still measurement data

      esp_now_send(rx2MAC, (uint8_t *)&currentTimingData, sizeof(currentTimingData));
      Serial.println("📤 RX1: Sending segment durations to RX2 (ESP-NOW) ✅");

      dataSentToNextHop = true;
      Serial.println("✅ RX1 sequence complete. Resetting for next TX signal or RESET command.");
      delay(2000); 
    }
  }
}

// --- ESP-NOW Receive Callback Function ---
void OnDataRecv(uint8_t *mac, uint8_t *incomingData, uint8_t len) {
  // Check if it's a ResetCommand from the final RX (RX4)
  if (len == sizeof(ResetCommand)) {
    ResetCommand resetCmd;
    memcpy(&resetCmd, incomingData, sizeof(resetCmd));
    if (resetCmd.command == 0) { 
      dataReceivedFromPreviousHop = false;
      dataSentToNextHop = false;
      memset(&currentTimingData, 0, sizeof(currentTimingData)); // Clear stored data
      rx1_data_reception_millis = 0;
      Serial.println("\n🔄 RX1 received ESP-NOW RESET signal from RX4. Resetting state.");
      return; 
    }
  }
  
  // If not a reset, then it should be TimingData from TX
  if (len == sizeof(TimingData)) {
    memcpy(&currentTimingData, incomingData, sizeof(currentTimingData));

    if (currentTimingData.resetSignal) { // This handles if previous hop forwards a reset (less efficient but robust)
      dataReceivedFromPreviousHop = false;
      dataSentToNextHop = false;
      memset(&currentTimingData, 0, sizeof(currentTimingData)); // Clear stored data
      rx1_data_reception_millis = 0;
      Serial.println("\n🔄 RX1 received FORWARDED ESP-NOW RESET signal. Resetting state.");
      return;
    }

    rx1_data_reception_millis = millis();
    dataReceivedFromPreviousHop = true;
    dataSentToNextHop = false; // Reset the 'sent' flag for a new sequence

    Serial.printf("\n✅ RX1: Received data from previous hop. Current segments: %d. Activating RX1 ultrasonic monitor.\n", currentTimingData.currentSegmentCount);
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
  long duration = pulseIn(ECHO_PIN, HIGH, 20000);
  if (duration == 0) return -1;
  return duration * 0.034 / 2;
}

