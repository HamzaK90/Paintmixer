#define IN1 22
#define IN2 24
#define ENA 44

void setup() {
  Serial.begin(115200);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(ENA, OUTPUT);
  Serial.println("Mixer test ready");
  Serial.println("Commands:");
  Serial.println("  F <speed>  - forward (speed 0-255)");
  Serial.println("  R <speed>  - reverse (speed 0-255)");
  Serial.println("  S          - stop");
}

void mixerForward(int speed) {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  analogWrite(ENA, speed);
  Serial.println("Forward at speed " + String(speed));
}

void mixerReverse(int speed) {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  analogWrite(ENA, speed);
  Serial.println("Reverse at speed " + String(speed));
}

void mixerStop() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  analogWrite(ENA, 0);
  Serial.println("Stopped");
}

void loop() {
  if (Serial.available()) {
    String input = Serial.readStringUntil('\n');
    input.trim();

    if (input.startsWith("F ") || input.startsWith("f ")) {
      int speed = input.substring(2).toInt();
      speed = constrain(speed, 0, 255);
      mixerForward(speed);
    }
    else if (input.startsWith("R ") || input.startsWith("r ")) {
      int speed = input.substring(2).toInt();
      speed = constrain(speed, 0, 255);
      mixerReverse(speed);
    }
    else if (input == "S" || input == "s") {
      mixerStop();
    }
    else {
      Serial.println("Unknown command");
    }
  }
}