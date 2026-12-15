#include <Servo.h>

// ================== SETTINGS ==================
#define CALIBRATE false   // true = print colour numbers, false = sort balls

// Colour sensor pins (TCS3200)
#define S0  4
#define S1  5
#define S2  6
#define S3  7
#define OUT 8

// Servo pins
#define SORTER_PIN 9     // Servo 1: moves the chute to the right bin
#define FEEDER_PIN 10    // Servo 2: carries the ball to the sensor and drops it

// Feeder servo angles (change to match your structure)
#define FEEDER_PICK    180
#define FEEDER_SENSOR  90
#define FEEDER_DROP    50

// Sorter servo angle for each colour bin (change to match your structure)
//                      Red  Yellow Purple Orange Blue
int slotAngle[3]    = {  30,   87,    140,   };
int rejectAngle     = 90;

// Timing (milliseconds)
#define SETTLE_TIME  600
#define MOVE_TIME    700

// Matching rules (raw units)
#define MAX_DIFFERENCE 45   // best match must be closer than this
#define MIN_GAP        12   // best must beat second-best by at least this
#define MAX_TRIES      3    // measure again this many times if unsure

// ================== YOUR COLOUR TABLE (raw R, G, B) ==================
float colors[3][3] = {
  {146, 198, 159},   // Red
  {119, 140, 163},   // Yellow
  {187, 183, 133}    // Blue
};

const char* names[3] = {"Red", "Yellow",  "Blue"};

// ================== OBJECTS ==================
Servo sorter;
Servo feeder;

// ================== FUNCTIONS ==================

// Read one colour filter (average of 10 readings)
float readFilter(bool s2, bool s3) {
  digitalWrite(S2, s2);
  digitalWrite(S3, s3);
  delay(30);
  long total = 0;
  for (int i = 0; i < 10; i++) {
    total += pulseIn(OUT, LOW);
  }
  return total / 10.0;
}

void readRGB(float &r, float &g, float &b) {
  r = readFilter(LOW, LOW);     // red filter
  g = readFilter(HIGH, HIGH);   // green filter
  b = readFilter(LOW, HIGH);    // blue filter
}

// Returns 0-4 for a colour, -1 if no good match, -2 if two colours too close
int detectColor() {
  float r, g, b;
  readRGB(r, g, b);

  Serial.print("R:"); Serial.print(r, 0);
  Serial.print(" G:"); Serial.print(g, 0);
  Serial.print(" B:"); Serial.print(b, 0);

  int bestIdx = -1;
  float best = 9999, second = 9999;

  for (int i = 0; i < 5; i++) {
    float d = abs(r - colors[i][0]) + abs(g - colors[i][1]) + abs(b - colors[i][2]);
    if (d < best) {
      second = best;
      best = d;
      bestIdx = i;
    } else if (d < second) {
      second = d;
    }
  }

  Serial.print("  -> closest: "); Serial.print(names[bestIdx]);
  Serial.print(" (diff "); Serial.print(best, 0);
  Serial.print(", gap "); Serial.print(second - best, 0);
  Serial.println(")");

  if (best > MAX_DIFFERENCE) return -1;
  if (second - best < MIN_GAP) return -2;
  return bestIdx;
}

// Calibration: average of 20 readings
void calibrateBall() {
  float rSum = 0, gSum = 0, bSum = 0;
  for (int i = 0; i < 20; i++) {
    float r, g, b;
    readRGB(r, g, b);
    rSum += r; gSum += g; bSum += b;
  }
  Serial.print("{");
  Serial.print(rSum / 20, 0); Serial.print(", ");
  Serial.print(gSum / 20, 0); Serial.print(", ");
  Serial.print(bSum / 20, 0);
  Serial.println("},");
}

// ================== SETUP ==================
void setup() {
  pinMode(S0, OUTPUT);
  pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT);
  pinMode(S3, OUTPUT);
  pinMode(OUT, INPUT);

  digitalWrite(S0, HIGH);   // 20% frequency scaling
  digitalWrite(S1, LOW);

  sorter.attach(SORTER_PIN);
  feeder.attach(FEEDER_PIN);

  feeder.write(FEEDER_PICK);
  sorter.write(rejectAngle);

  Serial.begin(9600);
  delay(1000);
  Serial.println(CALIBRATE ? "CALIBRATE MODE" : "SORT MODE");
}

// ================== MAIN LOOP ==================
void loop() {
  // 1. Pick up a ball
  feeder.write(FEEDER_PICK);
  delay(MOVE_TIME);

  // 2. Move it under the sensor
  feeder.write(FEEDER_SENSOR);
  delay(MOVE_TIME + SETTLE_TIME);

  if (CALIBRATE) {
    calibrateBall();
    sorter.write(rejectAngle);
  } else {
    // 3. Detect colour (try again if unsure)
    int c = -1;
    for (int t = 0; t < MAX_TRIES; t++) {
      c = detectColor();
      if (c >= 0) break;
      delay(200);
    }

    if (c >= 0) {
      Serial.print("Colour: "); Serial.println(names[c]);
      sorter.write(slotAngle[c]);
    } else {
      Serial.println("Colour: not sure -> reject bin");
      sorter.write(rejectAngle);
    }
    delay(MOVE_TIME);
  }

  // 4. Drop the ball into the chute
  feeder.write(FEEDER_DROP);
  delay(MOVE_TIME);
}