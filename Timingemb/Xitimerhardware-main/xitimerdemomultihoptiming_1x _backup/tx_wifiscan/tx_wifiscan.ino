#include <ESP8266WiFi.h>
#include <espnow.h>
#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>

// --- Pin Definitions ---
#define TRIG_PIN D0 // GPIO16 (D0 on NodeMCU)
#define ECHO_PIN D8 // GPIO15 (D8 on NodeMCU, requires 10k pull-down if used as output during boot)

#define NRF_CE_PIN D2  // GPIO4 (D2 on NodeMCU)
#define NRF_CSN_PIN D1 // GPIO5 (D1 on NodeMCU)

RF24 radio(NRF_CE_PIN, NRF_CSN_PIN);

// --- NRF Addresses ---
const byte NRF_START_SIGNAL_ADDRESS[6] = "STRT1"; // RX2 sends "start" to TX on this
const byte NRF_TX_TO_RX2_ADDRESS[6] = "TX2R2";    // TX sends "confirmation" to RX2 on this
const byte NRF_RESET_SIGNAL_ADDRESS[6] = "RSTTX"; // RX2 sends "reset" to TX on this

// --- ESP-NOW MAC Addresses ---
// IMPORTANT: Replace with your actual RX1 MAC Address!
uint8_t rx1MAC[] = {0xEC, 0x64, 0xC9, 0xCE, 0x0F, 0xDE};

// --- Data Structs ---
// Data structure for sending TX's segment duration to RX1
struct TxToRx1Data {
  unsigned long txSegmentDurationMillis; // Time from TX receiving START to TX detecting object
};

// --- Global State Variables ---
bool startSignalReceived = false; // Controls when TX's ultrasonic monitoring is active
unsigned long tx_start_signal_reception_millis; // TX's millis() when it received the NRF START signal

// --- Function Prototypes ---
float measureDistance(); // Forward declaration for the distance measurement function

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // --- NRF24L01 Setup ---
  if (!radio.begin()) {
    Serial.println("❌ TX NRF Init Failed! Check wiring & power (add 10uF cap across NRF's VCC/GND). Halting.");
    while (1); // Halt if NRF fails to initialize
  }
  radio.setPALevel(RF24_PA_LOW); // Set power level (LOW, RF24_PA_MAX, etc.)
  radio.setDataRate(RF24_1MBPS);   // Set data rate (RF24_2MBPS, RF24_1MBPS, RF24_250KBPS)
  
  // TX listens for START signal AND RESET signal from RX2
  radio.openReadingPipe(1, NRF_START_SIGNAL_ADDRESS); 
  radio.openReadingPipe(2, NRF_RESET_SIGNAL_ADDRESS); // New pipe for reset signal
  radio.startListening(); // Start listening for incoming NRF data

  // --- ESP-NOW Setup ---
  WiFi.mode(WIFI_STA); // Set WiFi to Station mode for ESP-NOW
  if (esp_now_init() != 0) {
    Serial.println("❌ TX ESP-NOW Init Failed!");
    return; // Return if ESP-NOW fails to initialize
  }
  esp_now_set_self_role(ESP_NOW_ROLE_CONTROLLER); // TX acts as a controller to send data
  // Add RX1 as a peer to send ESP-NOW data to it
  if (esp_now_add_peer(rx1MAC, ESP_NOW_ROLE_SLAVE, 1, NULL, 0) != 0) {
    Serial.println("❌ Failed to add RX1 as ESP-NOW peer");
  } else {
    Serial.println("✅ RX1 added as ESP-NOW peer");
  }

  Serial.println("✅ TX Ready. Waiting for NRF START or RESET signal from RX2.");
}

void loop() {
  // --- NRF Signal Reception (START or RESET) ---
  if (radio.available()) {
    byte pipeNum;
    if (radio.available(&pipeNum)) { // Check which pipe received data
      if (pipeNum == 1) { // Data from NRF_START_SIGNAL_ADDRESS
        int receivedSignal;
        radio.read(&receivedSignal, sizeof(receivedSignal));
        if (receivedSignal == 1 && !startSignalReceived) {
          startSignalReceived = true; // Set flag to activate ultrasonic monitoring
          tx_start_signal_reception_millis = millis(); // Record THIS board's millis() when START received
          Serial.println("\n📡 TX received NRF START signal from RX2. Activating ultrasonic monitor.");
        }
      } else if (pipeNum == 2) { // Data from NRF_RESET_SIGNAL_ADDRESS
        int receivedSignal;
        radio.read(&receivedSignal, sizeof(receivedSignal));
        if (receivedSignal == 0) { // Assuming 0 is the reset signal
          startSignalReceived = false; // Reset the flag
          Serial.println("\n🔄 TX received NRF RESET signal from RX2. Resetting state.");
        }
      }
    }
  }

  // --- TX's Ultrasonic Measurement and Transmission ---
  // This block runs only if the start signal has been received and not yet processed
  if (startSignalReceived) {
    float d = measureDistance(); // Measure distance using the ultrasonic sensor

    // Check if an object is detected (within a reasonable range, e.g., 0-20 cm)
    if (d > 0 && d < 20.0) {
      unsigned long tx_detection_millis = millis(); // Record TX's current millis() at detection

      // Calculate TX's segment duration (from NRF START reception to TX detection)
      unsigned long txSegmentDurationMillis = tx_detection_millis - tx_start_signal_reception_millis;
      Serial.printf("TX Ultrasonic detected object. TX segment duration: %lu ms\n", txSegmentDurationMillis);

      // --- Send TX's segment duration to RX1 via ESP-NOW ---
      TxToRx1Data dataToRx1 = {txSegmentDurationMillis};
      esp_now_send(rx1MAC, (uint8_t *)&dataToRx1, sizeof(dataToRx1));
      Serial.println("📤 TX: Sending segment duration to RX1 (ESP-NOW) ✅");

      // --- Send a simple confirmation to RX2 via NRF (RX2 doesn't use this for timing calculations, just status) ---
      radio.stopListening(); // Stop listening before sending (NRF requirement)
      radio.openWritingPipe(NRF_TX_TO_RX2_ADDRESS); // Open pipe to send confirmation to RX2
      int confirmationSignal = 1; // Simple signal to indicate detection
      bool sentNRF = radio.write(&confirmationSignal, sizeof(confirmationSignal));
      Serial.println(sentNRF ? "📤 TX: Sent confirmation to RX2 (NRF) ✅" : "❌ TX: Failed to send confirmation to RX2 (NRF)");
      
      // Resume listening on both pipes
      radio.startListening(); 
      // radio.openReadingPipe(1, NRF_START_SIGNAL_ADDRESS); 
      // radio.openReadingPipe(2, NRF_RESET_SIGNAL_ADDRESS);

      Serial.println("✅ TX sequence complete. Resetting for next start signal.");
      startSignalReceived = false; // Reset the flag for the next timing sequence
      delay(500); // Debounce delay to prevent immediate re-trigger by the same object
    }
  }
}

// --- Helper Function: Measures distance with the ultrasonic sensor ---
float measureDistance() {
  digitalWrite(TRIG_PIN, LOW);    // Ensure Trig pin is low
  delayMicroseconds(2);           // Wait a bit
  digitalWrite(TRIG_PIN, HIGH);   // Send 10us pulse to trigger
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);    // End pulse

  // Measure the duration of the echo pulse (timeout after 20ms)
  long duration = pulseIn(ECHO_PIN, HIGH, 8000);
  if (duration == 0) return -1; // Return -1 if no echo received (timeout)

  // Calculate distance in cm (speed of sound = 0.034 cm/us)
  return duration * 0.034 / 2;
}       
