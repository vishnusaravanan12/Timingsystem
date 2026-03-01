// #include <SPI.h>
// #include <nRF24L01.h>
// #include <RF24.h>

// #define TRIG_PIN D0
// #define ECHO_PIN D8

// RF24 radio(D2, D1);
// const byte txAddress[6] = "00002";
// const byte rxResponseAddress[6] = "00001";

// enum TxState {
//   WAITING_FOR_READY,
//   IDLE,
//   WAITING_FOR_RX_ACK
// };

// TxState currentState = WAITING_FOR_READY;
// unsigned long lastMeasurement = 0;
// bool objectDetectedLast = false;
// const float DETECTION_THRESHOLD_CM = 20.0;
// const unsigned long MEASUREMENT_INTERVAL = 100;

// void setup() {
//   Serial.begin(115200);
//   pinMode(TRIG_PIN, OUTPUT);
//   pinMode(ECHO_PIN, INPUT);

//   if (!radio.begin()) {
//     Serial.println("❌ NRF24L01 init failed");
//     while (1);
//   }

//   radio.setPALevel(RF24_PA_LOW);
//   radio.openReadingPipe(0, rxResponseAddress);
//   radio.startListening();

//   Serial.println("🕹️ TX Ready. Waiting for RX 'ready' signal...");
// }

// void loop() {
//   switch (currentState) {
//     case WAITING_FOR_READY:
//       if (radio.available()) {
//         int response;
//         radio.read(&response, sizeof(response));
//         if (response == 100) {
//           Serial.println("🟢 RX is ready! Switching to object detection mode.");
//           radio.stopListening();
//           radio.openWritingPipe(txAddress);
//           currentState = IDLE;
//         }
//       }
//       break;

//     case IDLE:
//       if (millis() - lastMeasurement > MEASUREMENT_INTERVAL) {
//         lastMeasurement = millis();
//         float dist = measureDistance();
//         bool detected = (dist > 0 && dist <= DETECTION_THRESHOLD_CM);

//         if (detected && !objectDetectedLast) {
//           objectDetectedLast = true;
//           int signal = 1;
//           bool success = radio.write(&signal, sizeof(signal));
//           if (success) {
//             Serial.println("📤 Object detected. Sent start signal (1) to RX.");
//             radio.openReadingPipe(0, rxResponseAddress);
//             radio.startListening();
//             currentState = WAITING_FOR_RX_ACK;
//           }
//         } else if (!detected && objectDetectedLast) {
//           objectDetectedLast = false;
//         }
//       }
//       break;

//     case WAITING_FOR_RX_ACK:
//       if (radio.available()) {
//         int ack;
//         radio.read(&ack, sizeof(ack));
//         if (ack == 2) {
//           Serial.println("✅ RX confirmed success. Returning to WAITING_FOR_READY.");
//         } else if (ack == 3) {
//           Serial.println("⚠️ RX failed to store data.");
//         }
//         currentState = WAITING_FOR_READY;
//         radio.startListening();
//       }
//       break;
//   }
// }

// float measureDistance() {
//   digitalWrite(TRIG_PIN, LOW);
//   delayMicroseconds(2);
//   digitalWrite(TRIG_PIN, HIGH);
//   delayMicroseconds(10);
//   digitalWrite(TRIG_PIN, LOW);
//   long duration = pulseIn(ECHO_PIN, HIGH, 20000);
//   return duration * 0.034 / 2;
// }
#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>

#define TRIG_PIN D0
#define ECHO_PIN D8

RF24 radio(D2, D1);
const byte txAddress[6] = "00002";
const byte rxResponseAddress[6] = "00001";  

enum TxState {
  WAITING_FOR_READY,
  IDLE,
  WAITING_FOR_RX_ACK
};

TxState currentState = WAITING_FOR_READY;
unsigned long lastMeasurement = 0;
bool objectDetectedLast = false;
const float DETECTION_THRESHOLD_CM = 20.0;
const unsigned long MEASUREMENT_INTERVAL = 100;

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  if (!radio.begin()) {
    Serial.println("❌ NRF24L01 init failed");
    while (1);
  }

  radio.setPALevel(RF24_PA_LOW);
  radio.openReadingPipe(0, rxResponseAddress);
  radio.startListening();

  Serial.println("🕹️ TX Ready. Waiting for RX 'ready' signal...");
}

void loop() {
  switch (currentState) {
    case WAITING_FOR_READY:
      if (radio.available()) {
        int response;
        radio.read(&response, sizeof(response));
        if (response == 100) {
          Serial.println("🟢 RX is ready! Switching to object detection mode.");
          radio.stopListening();
          radio.openWritingPipe(txAddress);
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
          bool success = radio.write(&signal, sizeof(signal));
          if (success) {
            Serial.println("📤 Object detected. Sent start signal (1) to RX.");
            radio.openReadingPipe(0, rxResponseAddress);
            radio.startListening();
            currentState = WAITING_FOR_RX_ACK;
          }
        } else if (!detected && objectDetectedLast) {
          objectDetectedLast = false;
        }
      }
      break;

      case WAITING_FOR_RX_ACK:
      if (radio.available()) {
        int ack;
        radio.read(&ack, sizeof(ack));
        if (ack == 2) {
          Serial.println("✅ RX confirmed success. Returning to WAITING_FOR_READY.");
        } else if (ack == 3) {
          Serial.println("⚠️ RX failed to store data.");
        }

        // 🛠️ Reset to listen for new /start signal from RX
        radio.stopListening();
        radio.openReadingPipe(0, rxResponseAddress);
        radio.startListening();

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
