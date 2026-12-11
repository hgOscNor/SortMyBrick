#include <Arduino.h>
#include <Servo.h>

Servo myServo;
const int servoPin = D2; // GPIO 14
int currentPulse = 1500; // Start at safe center

void setup() {
  Serial.begin(115200);
  // Attach with wide bounds (400us to 2600us) so writeMicroseconds isn't clamped
  myServo.attach(servoPin, 400, 2600);
  myServo.writeMicroseconds(currentPulse);
  delay(5000);
  Serial.println("\n--- Servo Pulse Calibration ---");
  Serial.println("Enter a microsecond value (e.g., 500 to 2500) and press Enter.");
  Serial.print("Current pulse: ");
  Serial.println(currentPulse);
}

void loop() {
  if (Serial.available() > 0) {
    int targetPulse = Serial.parseInt();
    // Clear trailing newline characters
    while (Serial.available() > 0) Serial.read();

    if (targetPulse >= 400 && targetPulse <= 2600) {
      currentPulse = targetPulse;
      myServo.writeMicroseconds(currentPulse);
      Serial.print("Moved to: ");
      Serial.print(currentPulse);
      Serial.println(" us");
    } else if (targetPulse != 0) {
      Serial.println("Out of safe test range (400 - 2600 us).");
    }
  }
}
// 550, 800, 1000, 1200, 

// Servo lucka;
// Servo hjul;

// const int luckaPin = D3;
// const int luckaOpen = 35;
// const int luckaClose = 110;

// const int hjulPin = D2;

// const int servoLow = 500;
// const int servoHigh = 2500;

// void setup() {
//     Serial.begin(115200);
//     lucka.attach(luckaPin, servoLow, servoHigh);
//     hjul.attach(hjulPin, servoLow, servoHigh);
//     pinMode(LED_BUILTIN, OUTPUT);
// }

// void loop() {
//     digitalWrite(LED_BUILTIN, HIGH);
//     lucka.write(luckaOpen);
//     hjul.write(180);
//     delay(2000);
//     digitalWrite(LED_BUILTIN, LOW);
//     lucka.write(luckaClose);
//     hjul.write(0);
//     delay(2000);
// }