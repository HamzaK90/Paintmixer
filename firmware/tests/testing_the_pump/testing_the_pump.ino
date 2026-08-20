#define NUM_PUMPS 5
#define STEPS_PER_ML 223
#define SYRINGE_CAPACITY 60.0

// pump pins: {PUL, DIR}
int pumpPins[NUM_PUMPS][2] = {
  {3, 4},    // pump 1 - Cyan
  {5, 6},    // pump 2 - Magenta
  {7, 8},    // pump 3 - Yellow
  {9, 10},   // pump 4 - Black
  {11, 12}   // pump 5 - White
};

// current volume in each syringe
float currentVolume[NUM_PUMPS] = {20.0, 20.0, 20.0, 20.0, 20.0};

const char* pumpNames[NUM_PUMPS] = {"Cyan", "Magenta", "Yellow", "Black", "White"};

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < NUM_PUMPS; i++) {
    pinMode(pumpPins[i][0], OUTPUT);
    pinMode(pumpPins[i][1], OUTPUT);
  }
  Serial.println("5-Pump system ready");
  Serial.println("Commands:");
  Serial.println("  P<n> D <ml>  - dispense ml from pump n");
  Serial.println("  P<n> F <ml>  - fill ml into pump n");
  Serial.println("  P<n> SET <ml>- set pump n volume manually");
  Serial.println("  S            - show all volumes");
  Serial.println("  R            - reset all to 0");
  Serial.println("Example: P1 D 10");
  showAll();
}

void runMotor(int pump, long steps, bool direction) {
  int PUL = pumpPins[pump][0];
  int DIR = pumpPins[pump][1];
  digitalWrite(DIR, direction);
  for (long i = 0; i < steps; i++) {
    digitalWrite(PUL, HIGH);
    delayMicroseconds(500);
    digitalWrite(PUL, LOW);
    delayMicroseconds(500);
  }
}

void dispense(int pump, float ml) {
  if (ml <= 0) {
    Serial.println("Invalid amount");
    return;
  }
  if (ml > currentVolume[pump]) {
    Serial.println("Pump " + String(pump + 1) + " (" + pumpNames[pump] +
                   "): not enough! Only " + String(currentVolume[pump]) + "ml");
    return;
  }
  long steps = ml * STEPS_PER_ML;
  Serial.println("Pump " + String(pump + 1) + " (" + pumpNames[pump] +
                 ") dispensing " + String(ml) + "ml (" + String(steps) + " steps)");
  runMotor(pump, steps, HIGH);
  currentVolume[pump] -= ml;
  Serial.println("Done - " + String(currentVolume[pump]) + "ml left");
}

void fill(int pump, float ml) {
  if (ml <= 0) {
    Serial.println("Invalid amount");
    return;
  }
  if (currentVolume[pump] + ml > SYRINGE_CAPACITY) {
    ml = SYRINGE_CAPACITY - currentVolume[pump];
    if (ml <= 0) {
      Serial.println("Pump " + String(pump + 1) + " already full");
      return;
    }
    Serial.println("Filling only " + String(ml) + "ml to reach capacity");
  }
  long steps = ml * STEPS_PER_ML;
  Serial.println("Pump " + String(pump + 1) + " (" + pumpNames[pump] +
                 ") filling " + String(ml) + "ml (" + String(steps) + " steps)");
  runMotor(pump, steps, LOW);
  currentVolume[pump] += ml;
  Serial.println("Done - " + String(currentVolume[pump]) + "ml");
}

void showAll() {
  Serial.println("--- Syringe volumes ---");
  for (int i = 0; i < NUM_PUMPS; i++) {
    Serial.println("Pump " + String(i + 1) + " (" + pumpNames[i] + "): " +
                   String(currentVolume[i]) + "ml");
  }
}

void loop() {
  if (Serial.available()) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    input.toUpperCase();

    // global commands
    if (input == "S") {
      showAll();
      return;
    }
    if (input == "R") {
      for (int i = 0; i < NUM_PUMPS; i++) currentVolume[i] = 0;
      Serial.println("All pumps reset to 0ml");
      return;
    }

    // pump commands must start with P
    if (input.startsWith("P")) {
      int pumpNum = input.substring(1, 2).toInt(); // P1 -> 1
      if (pumpNum < 1 || pumpNum > NUM_PUMPS) {
        Serial.println("Invalid pump number (1-" + String(NUM_PUMPS) + ")");
        return;
      }
      int pump = pumpNum - 1; // zero index

      // find the rest after "P<n> "
      int spaceIndex = input.indexOf(' ');
      if (spaceIndex == -1) {
        Serial.println("Bad command format");
        return;
      }
      String rest = input.substring(spaceIndex + 1);
      rest.trim();

      if (rest.startsWith("D ")) {
        float ml = rest.substring(2).toFloat();
        dispense(pump, ml);
      }
      else if (rest.startsWith("F ")) {
        float ml = rest.substring(2).toFloat();
        fill(pump, ml);
      }
      else if (rest.startsWith("SET ")) {
        float ml = rest.substring(4).toFloat();
        currentVolume[pump] = ml;
        Serial.println("Pump " + String(pumpNum) + " set to " + String(ml) + "ml");
      }
      else {
        Serial.println("Unknown pump command");
      }
    }
    else {
      Serial.println("Unknown command");
    }
  }
}