#include <ESP8266WiFi.h>
#include <espnow.h>

// --- Pin Definitions ---
#define TRIG_PIN D0 // GPIO16 (D0 on NodeMCU)
#define ECHO_PIN D8 // GPIO15 (D8 on NodeMCU)

// --- ESP-NOW MAC Addresses ---
// IMPORTANT: Replace with your actual RX2 and RX4 MAC Addresses!
uint8_t rx2MAC[] = {0xEC, 0x64, 0xC9, 0xCD, 0xFA, 0x6E};  // Placeholder for RX2's MAC Address (previous hop)
uint8_t rx4MAC[] = {0xD8, 0xF1, 0x5B, 0x12, 0x92, 0xA8}; // Placeholder for RX4's MAC Address (next hop and reset sender)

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
bool dataReceivedFromPreviousHop = false; 
bool dataSentToNextHop = false;           
TimingData currentTimingData;             
unsigned long rx3_data_reception_millis;  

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
    Serial.println("❌ RX3 ESP-NOW Init Failed!");
    return;
  }
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO); 
  esp_now_register_recv_cb(OnDataRecv);

  // Add peers: RX2 (to receive from), RX4 (to send to, and receive reset from)
  if (esp_now_add_peer(rx2MAC, ESP_NOW_ROLE_CONTROLLER, 1, NULL, 0) != 0) { 
    Serial.println("❌ Failed to add RX2 as ESP-NOW peer");
  }
  if (esp_now_add_peer(rx4MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0) != 0) { 
    Serial.println("❌ Failed to add RX4 (Final) as ESP-NOW peer");
  }

  Serial.println("✅ RX3 Ready. Waiting for ESP-NOW data from RX2 or RESET from RX4.");
}

void loop() {
  if (dataReceivedFromPreviousHop && !dataSentToNextHop) {
    float d = measureDistance();
    if (d > 0 && d < 20.0) {
      unsigned long rx3_detection_millis = millis();
      unsigned long rx3SegmentDurationMillis = rx3_detection_millis - rx3_data_reception_millis;
      Serial.printf("RX3 Ultrasonic detected object. RX3 segment duration: %lu ms\n", rx3SegmentDurationMillis);
      Serial.printf("📍 RX3 Split3: RX2 ➝ RX3 = %.3f s\n", rx3SegmentDurationMillis / 1000.0);
      currentTimingData.segmentDurations[currentTimingData.currentSegmentCount] = rx3SegmentDurationMillis;
      currentTimingData.currentSegmentCount++;
      currentTimingData.resetSignal = false;

      esp_now_send(rx4MAC, (uint8_t *)&currentTimingData, sizeof(currentTimingData));
      Serial.println("📤 RX3: Sending segment durations to RX4 (ESP-NOW) ✅");

      dataSentToNextHop = true;
      Serial.println("✅ RX3 sequence complete. Resetting for next signal or RESET command.");
      delay(2000); 
    }
  }
}

// --- ESP-NOW Receive Callback Function ---
void OnDataRecv(uint8_t *mac, uint8_t *incomingData, uint8_t len) {
  if (len == sizeof(ResetCommand)) {
    ResetCommand resetCmd;
    memcpy(&resetCmd, incomingData, sizeof(resetCmd));
    if (resetCmd.command == 0) { 
      dataReceivedFromPreviousHop = false;
      dataSentToNextHop = false;
      memset(&currentTimingData, 0, sizeof(currentTimingData)); 
      rx3_data_reception_millis = 0;
      Serial.println("\n🔄 RX3 received ESP-NOW RESET signal from RX4. Resetting state.");
      return; 
    }
  }
  
  if (len == sizeof(TimingData)) {
    memcpy(&currentTimingData, incomingData, sizeof(currentTimingData));

    if (currentTimingData.resetSignal) {
      dataReceivedFromPreviousHop = false;
      dataSentToNextHop = false;
      memset(&currentTimingData, 0, sizeof(currentTimingData));
      rx3_data_reception_millis = 0;
      Serial.println("\n🔄 RX3 received FORWARDED ESP-NOW RESET signal. Resetting state.");
      return;
    }

    rx3_data_reception_millis = millis();
    dataReceivedFromPreviousHop = true;
    dataSentToNextHop = false; 

    Serial.printf("\n✅ RX3: Received data from previous hop. Current segments: %d. Activating RX3 ultrasonic monitor.\n", currentTimingData.currentSegmentCount);
  } else {
    Serial.print("RX3: Received ESP-NOW data of unexpected length: ");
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
