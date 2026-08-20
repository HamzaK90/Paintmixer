#define TRIG 52
#define ECHO 53
//12.5 cm empty bottel
void setup() {
  Serial.begin(115200);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  Serial.println("Ultrasonic sensor test ready");
}

float readDistance() {
  // send 10us trigger pulse
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);

  // read echo pulse duration in microseconds
  long duration = pulseIn(ECHO, HIGH, 30000); // timeout 30ms (~5m max)

  if (duration == 0) {
    return -1; // no echo received
  }

  // distance = (duration * speed of sound) / 2
  // speed of sound = 0.0343 cm/us
  float distance = duration * 0.0343 / 2.0;
  return distance;
}

void loop() {
  float distance = readDistance();

  if (distance < 0) {
    Serial.println("No echo - out of range or not connected");
  } else {
    Serial.println("Distance: " + String(distance, 1) + " cm");
  }

  delay(500);
}