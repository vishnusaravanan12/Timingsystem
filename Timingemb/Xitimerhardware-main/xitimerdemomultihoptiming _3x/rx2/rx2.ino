#include <ESP8266WiFi.h>
#include <espnow.h>

// --- Pin Definitions ---
#define TRIG_PIN D0 // GPIO16 (D0 on NodeMCU)
#define ECHO_PIN D8 // GPIO15 (D8 on NodeMCU)

// --- ESP-NOW MAC Addresses ---
// IMPORTANT: Replace with your actual RX1, RX3, and RX4 MAC Addresses!
uint8_t rx1MAC[] = {0xEC, 0x64, 0xC9, 0xCE, 0x0F, 0x20};// Placeholder for RX1's MAC Address (previous hop)
uint8_t rx3MAC[] = {0xEC, 0x64, 0xC9, 0xCE, 0x0F, 0xDE};// Placeholder for RX3's MAC Address (next hop)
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
bool dataReceivedFromPreviousHop = false; 
bool dataSentToNextHop = false;           
TimingData currentTimingData;             
unsigned long rx2_data_reception_millis;  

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
    Serial.println("❌ RX2 ESP-NOW Init Failed!");
    return;
  }
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO); 
  esp_now_register_recv_cb(OnDataRecv);

  // Add peers: RX1 (to receive from), RX3 (to send to), RX4 (to receive reset from)
  if (esp_now_add_peer(rx1MAC, ESP_NOW_ROLE_CONTROLLER, 1, NULL, 0) != 0) { 
    Serial.println("❌ Failed to add RX1 as ESP-NOW peer");
  }
  if (esp_now_add_peer(rx3MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0) != 0) { 
    Serial.println("❌ Failed to add RX3 as ESP-NOW peer");
  }
  if (esp_now_add_peer(rx4MAC, ESP_NOW_ROLE_CONTROLLER, 1, NULL, 0) != 0) { 
    Serial.println("❌ Failed to add RX4 (Final) as ESP-NOW peer for reset");
  }

  Serial.println("✅ RX2 Ready. Waiting for ESP-NOW data from RX1 or RESET from RX4.");
}

void loop() {
  if (dataReceivedFromPreviousHop && !dataSentToNextHop) {
    float d = measureDistance();
    if (d > 0 && d < 20.0) {
      unsigned long rx2_detection_millis = millis();
      unsigned long rx2SegmentDurationMillis = rx2_detection_millis - rx2_data_reception_millis;
      Serial.printf("RX2 Ultrasonic detected object. RX2 segment duration: %lu ms\n", rx2SegmentDurationMillis);
       Serial.printf("📍 RX2 Split2: RX1 ➝ RX2 = %.3f s\n", rx2SegmentDurationMillis / 1000.0);
      currentTimingData.segmentDurations[currentTimingData.currentSegmentCount] = rx2SegmentDurationMillis;
      currentTimingData.currentSegmentCount++;
      currentTimingData.resetSignal = false;

      esp_now_send(rx3MAC, (uint8_t *)&currentTimingData, sizeof(currentTimingData));
      Serial.println("📤 RX2: Sending segment durations to RX3 (ESP-NOW) ✅");

      dataSentToNextHop = true;
      Serial.println("✅ RX2 sequence complete. Resetting for next signal or RESET command.");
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
      rx2_data_reception_millis = 0;
      Serial.println("\n🔄 RX2 received ESP-NOW RESET signal from RX4. Resetting state.");
      return; 
    }
  }
  
  if (len == sizeof(TimingData)) {
    memcpy(&currentTimingData, incomingData, sizeof(currentTimingData));

    if (currentTimingData.resetSignal) {
      dataReceivedFromPreviousHop = false;
      dataSentToNextHop = false;
      memset(&currentTimingData, 0, sizeof(currentTimingData));
      rx2_data_reception_millis = 0;
      Serial.println("\n🔄 RX2 received FORWARDED ESP-NOW RESET signal. Resetting state.");
      return;
    }

    rx2_data_reception_millis = millis();
    dataReceivedFromPreviousHop = true;
    dataSentToNextHop = false; 

    Serial.printf("\n✅ RX2: Received data from previous hop. Current segments: %d. Activating RX2 ultrasonic monitor.\n", currentTimingData.currentSegmentCount);
  } else {
    Serial.print("RX2: Received ESP-NOW data of unexpected length: ");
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
