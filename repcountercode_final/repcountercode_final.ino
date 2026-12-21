#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "RepCycleTracker.h"

TwoWire I2C_OLED = TwoWire(1);

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &I2C_OLED, OLED_RESET);

Adafruit_MPU6050 mpu;

const int BUTTON_POWER = 32;
const int BUTTON_REST = 33;

bool lastPowerState = HIGH;
bool lastRestState = HIGH;

// power button: simple press toggle
bool deviceOn = true;

// rest button state machine
enum RestBtnState {
  REST_IDLE,
  REST_HELD_ENTERING,
  REST_IN_SELECTOR,
  REST_HELD_EXITING
};
RestBtnState restBtnState = REST_IDLE;
unsigned long restBtnHoldStart = 0;
const unsigned long HOLD_TIME = 1000;  // ms to hold to enter/exit selector

const int VIBRATION_PIN = 27;

unsigned long buzzStartedAt = 0;
unsigned long buzzDuration = 0;

void buzz(int ms) {
  digitalWrite(VIBRATION_PIN, HIGH);
  buzzStartedAt = millis();
  buzzDuration = ms;
}

float angle = 0;
float lastMotionAngle = 0;
bool angleInitialized = false;
RepCycleTracker repCycle;

int fullReps = 0;
int partialReps = 0;

float calibratedRange = 0;
float partialRepThreshold = 0;

float calibrationMean = 0;
int calibrationReps = 0;
const int calibrationTarget = 2;
const float calibrationTolerance = 0.20;  // calibration amplitudes must agree within 20%

unsigned long lastTime = 0;
unsigned long lastMotionTime = 0;
unsigned long restStart = 0;
unsigned long lastDisplayUpdate = 0;

unsigned long restDuration = 60000;
const unsigned long restStep = 30000;
const unsigned long restMax = 300000;

const float fullRepRangeRatio = 0.80;      // accept 80% of the calibrated full range
const float partialRepRangeRatio = 0.60;   // reject smaller incidental excursions
const float meaningfulMotionAngle = 15.0;  // ignore small wrist adjustments (degrees)
const unsigned long stillDuration = 8000;
const unsigned long detectionStillDuration = 10000;

enum State { IDLE, DETECTING, COUNTING, RESTING };
State currentState = DETECTING;

String formatTime(unsigned long ms) {
  if (ms == 0) return "00:00";
  unsigned int seconds = (ms / 1000 > 5999) ? 5999 : ms / 1000;
  char buf[6];
  snprintf(buf, sizeof(buf), "%02u:%02u", seconds / 60, seconds % 60);
  return String(buf);
}

// The default OLED font uses 6x8 pixels per character at text size 1.
void centeredText(const String& text, int y, int size = 1) {
  display.setTextSize(size);
  int width = text.length() * 6 * size;
  display.setCursor((SCREEN_WIDTH - width) / 2, y);
  display.print(text);
}

void screenHeader(const String& title) {
  display.clearDisplay();
  display.setTextWrap(false);
  display.fillRoundRect(0, 0, 128, 12, 3, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK);
  centeredText(title, 2);
  display.setTextColor(SSD1306_WHITE);
}

String countLabel(int count) { return count > 999 ? String("999+") : String(count); }

void drawOffScreen() {
  display.clearDisplay();
  display.setTextWrap(false);
  display.setTextColor(SSD1306_WHITE);
  // Simple power symbol.
  display.drawCircle(64, 16, 10, SSD1306_WHITE);
  display.fillRect(60, 4, 9, 10, SSD1306_BLACK);
  display.drawFastVLine(64, 3, 13, SSD1306_WHITE);
  centeredText("SLEEPING", 32);
  centeredText("Press POWER to wake", 51);
  display.display();
}

void drawDetectingScreen() {
  screenHeader("LET'S GET READY");
  centeredText("Do 2 full-range reps", 18);
  centeredText("to learn your range", 29);

  // Two calibration steps; the initial reps are included in the set count.
  for (int i = 0; i < calibrationTarget; ++i) {
    int x = 40 + i * 28;
    if (i < calibrationReps)
      display.fillRoundRect(x, 41, 20, 8, 2, SSD1306_WHITE);
    else
      display.drawRoundRect(x, 41, 20, 8, 2, SSD1306_WHITE);
  }
  centeredText(String(calibrationReps) + "/" + String(calibrationTarget) + " reps learned", 55);
  display.display();
}

void drawCountingScreen() {
  screenHeader("SET IN PROGRESS");
  display.setTextSize(1);
  display.setCursor(22, 17);
  display.print("FULL");
  display.setCursor(79, 17);
  display.print("PARTIAL");
  display.drawFastVLine(74, 17, 31, SSD1306_WHITE);

  String full = countLabel(fullReps);
  int size = fullReps > 999 ? 2 : 3;
  display.setTextSize(size);
  display.setCursor((74 - full.length() * 6 * size) / 2, 29);
  display.print(full);
  String partial = countLabel(partialReps);
  display.setTextSize(2);
  display.setCursor(76 + (52 - partial.length() * 12) / 2, 31);
  display.print(partial);

  display.drawFastHLine(0, 54, 128, SSD1306_WHITE);
  centeredText("Hold REST: timer", 57);
  display.display();
}

void drawSetFinishedScreen(unsigned long elapsed) {
  screenHeader("SET COMPLETE");
  centeredText("Full " + countLabel(fullReps) + "  Part " + countLabel(partialReps),
               17);
  unsigned long remaining = elapsed < restDuration ? restDuration - elapsed : 0;
  centeredText("REST", 29);
  // Round up so 00:00 appears only when the countdown has finished.
  centeredText(formatTime(((remaining + 999) / 1000) * 1000), 39, 2);
  display.drawRoundRect(4, 58, 120, 6, 2, SSD1306_WHITE);
  int progress = restDuration > 0 ? (remaining * 116UL) / restDuration : 0;
  if (progress > 0) display.fillRect(6, 60, progress, 2, SSD1306_WHITE);
  display.display();
}

void drawRestSelectorScreen() {
  screenHeader("REST TIMER");
  if (restDuration == 0)
    centeredText("OFF", 20, 3);
  else
    centeredText(formatTime(restDuration), 20, 3);
  centeredText("Tap REST: +30 sec", 47);
  centeredText("Hold REST: save", 57);
  display.display();
}

void fullReset() {
  angle = 0;
  lastMotionAngle = 0;
  angleInitialized = false;
  repCycle.reset();
  lastTime = millis();
  fullReps = partialReps = 0;
  calibratedRange = partialRepThreshold = 0;
  calibrationMean = 0;
  calibrationReps = 0;
  lastMotionTime = millis();
}

void processCycle(float amplitude) {
  Serial.print("Cycle amplitude: ");
  Serial.println(amplitude);

  if (currentState == DETECTING) {
    const float minDetectionAmplitude = 20.0;

    if (amplitude >= minDetectionAmplitude) {
      if (calibrationReps == 0) {
        calibrationMean = amplitude;

        calibrationReps = 1;
        Serial.print("First amplitude: ");
        Serial.println(amplitude);

      } else if (abs(amplitude - calibrationMean) <= calibrationMean * calibrationTolerance) {
        calibrationReps++;
        calibrationMean = (calibrationMean * (calibrationReps - 1) + amplitude) / calibrationReps;

        Serial.print("Periodic ");
        Serial.print(calibrationReps);
        Serial.print("/");
        Serial.println(calibrationTarget);

        if (calibrationReps >= calibrationTarget) {
          calibratedRange = calibrationMean;
          partialRepThreshold = calibratedRange * partialRepRangeRatio;
          currentState = COUNTING;
          fullReps = calibrationReps;
          partialReps = 0;
          buzz(1000);
          Serial.println("Pattern confirmed: counting!");
          Serial.print("Full baseline: ");
          Serial.println(calibratedRange);
          Serial.print("Partial baseline: ");
          Serial.println(partialRepThreshold);
          Serial.print("Starting at rep: ");
          Serial.println(fullReps);
        }

      } else {
        calibrationReps = 1;
        calibrationMean = amplitude;
        Serial.println("Non-periodic: reset");
      }
    }

  } else if (currentState == COUNTING) {
    // Allow normal range variation without promoting half reps to full reps.
    if (amplitude >= calibratedRange * fullRepRangeRatio) {
      fullReps++;
      Serial.print("Full rep! Full: ");
      Serial.print(fullReps);
      Serial.print("  Partial: ");
      Serial.println(partialReps);
    } else if (amplitude >= partialRepThreshold) {
      partialReps++;
      Serial.print("Partial! Full: ");
      Serial.print(fullReps);
      Serial.print("  Partial: ");
      Serial.println(partialReps);
    } else {
      Serial.println("Too small: ignored");
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(BUTTON_POWER, INPUT_PULLUP);
  pinMode(BUTTON_REST, INPUT_PULLUP);
  pinMode(VIBRATION_PIN, OUTPUT);
  digitalWrite(VIBRATION_PIN, LOW);

  // OLED first
  I2C_OLED.begin(25, 26);
  delay(100);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS, true, false)) {
    Serial.println("SSD1306 not found");
    while (1);
  }
  display.clearDisplay();
  display.display();
  display.setTextColor(SSD1306_WHITE);
  Serial.println("SSD1306 ready");

  // then MPU6050
  Wire.begin(21, 22);
  delay(500);
  mpu.begin(0x68);
  mpu.enableCycle(false);
  mpu.enableSleep(false);
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  Serial.println("MPU6050 ready");

  lastTime = millis();
  lastMotionTime = millis();

  drawDetectingScreen();
  Serial.println("Ready");
}

void updateVibration(unsigned long now) {
  if (buzzDuration > 0 && now - buzzStartedAt >= buzzDuration) {
    digitalWrite(VIBRATION_PIN, LOW);
    buzzDuration = 0;
  }
}

void handleButtons(unsigned long now) {
  bool powerState = digitalRead(BUTTON_POWER);
  bool restState = digitalRead(BUTTON_REST);

  // power button: press to toggle on/off
  if (lastPowerState == HIGH && powerState == LOW) {
    if (deviceOn) {
      deviceOn = false;
      currentState = IDLE;
      fullReset();
      drawOffScreen();
      Serial.println("OFF");
    } else {
      deviceOn = true;
      currentState = DETECTING;
      fullReset();
      drawDetectingScreen();
      Serial.println("ON");
    }
  }
  lastPowerState = powerState;

  // A second hold exits the selector; releasing the entry hold leaves it open.
  switch (restBtnState) {
    case REST_IDLE:
      if (restState == LOW) {
        restBtnHoldStart = now;
        restBtnState = REST_HELD_ENTERING;
      }
      break;

    case REST_HELD_ENTERING:
      if (restState == HIGH) {
        // released before hold time: short press, do nothing yet
        restBtnState = REST_IDLE;
      } else if (now - restBtnHoldStart >= HOLD_TIME) {
        // held long enough: enter selector
        restBtnState = REST_IN_SELECTOR;
        drawRestSelectorScreen();
        Serial.println("Entered rest selector");
      }
      break;

    case REST_IN_SELECTOR:
      // inside selector: short press adds time
      if (lastRestState == HIGH && restState == LOW) {
        restBtnHoldStart = now;  // track for hold-to-exit
        restBtnState = REST_HELD_EXITING;
      }
      break;

    case REST_HELD_EXITING:
      if (restState == HIGH) {
        // released before hold time: was a short press, add 30 seconds
        restDuration += restStep;
        if (restDuration > restMax) restDuration = 0;
        drawRestSelectorScreen();
        Serial.print("Rest: ");
        Serial.print(restDuration / 1000);
        Serial.println("s");
        restBtnState = REST_IN_SELECTOR;
      } else if (now - restBtnHoldStart >= HOLD_TIME) {
        // held long enough: exit selector
        restBtnState = REST_IDLE;
        Serial.println("Exited rest selector");

        // redraw correct screen
        if (!deviceOn) {
          drawOffScreen();
        } else if (currentState == RESTING) {
          drawSetFinishedScreen(now - restStart);
        } else if (currentState == COUNTING) {
          drawCountingScreen();
        } else {
          drawDetectingScreen();
        }
      }
      break;
  }
  lastRestState = restState;
}

void updateMotion(unsigned long now) {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  float dt = (now - lastTime) / 1000.0;
  lastTime = now;

  float gyroRate = g.gyro.x * (180.0 / PI);
  float accelAngle = atan2(a.acceleration.y, a.acceleration.z) * (180.0 / PI);
  if (!angleInitialized || dt > 0.1f) {
    angle = lastMotionAngle = accelAngle;
    angleInitialized = true;
    repCycle.reset();
  } else {
    // Wrap the correction to avoid a false jump across +/-180 degrees.
    float predicted = angle + gyroRate * dt;
    float correction = accelAngle - predicted;
    while (correction > 180.0f) correction -= 360.0f;
    while (correction < -180.0f) correction += 360.0f;
    float alpha = 0.5f / (0.5f + dt);
    angle = predicted + (1.0f - alpha) * correction;
  }

  // Only substantial movement on the rep-tracking axis extends the set.
  // Gyro spikes and small wrist adjustments no longer restart inactivity.
  if ((currentState == DETECTING || currentState == COUNTING) &&
      abs(angle - lastMotionAngle) >= meaningfulMotionAngle) {
    lastMotionAngle = angle;
    lastMotionTime = now;
  }
}

void updateSetState(unsigned long now) {
  if (currentState == DETECTING || currentState == COUNTING) {
    unsigned long resetThreshold =
        (currentState == DETECTING) ? detectionStillDuration : stillDuration;

    if (now - lastMotionTime > resetThreshold) {
      // An unfinished excursion is not a completed rep.
      repCycle.reset();

      if (currentState == COUNTING) {
        currentState = RESTING;
        restStart = now;
        Serial.println("---------------------");
        Serial.println("Set ended!");
        Serial.print("Full reps:    ");
        Serial.println(fullReps);
        Serial.print("Partial reps: ");
        Serial.println(partialReps);
        Serial.println("---------------------");
        drawSetFinishedScreen(0);

      } else if (currentState == DETECTING) {
        calibrationReps = 0;
        calibrationMean = 0;

        Serial.println("Stillness reset: watching again");
      }

      lastMotionTime = now;
    }

    // Track every sample, including slow returns near the starting position.
    if (currentState == DETECTING || currentState == COUNTING) {
      float amplitude = 0;
      if (repCycle.update(angle, now, amplitude)) processCycle(amplitude);
    }

    // update display every 150ms
    if (now - lastDisplayUpdate > 150) {
      if (currentState == COUNTING)
        drawCountingScreen();
      else if (currentState == DETECTING)
        drawDetectingScreen();
      lastDisplayUpdate = now;
    }

  } else if (currentState == RESTING) {
    unsigned long elapsed = now - restStart;

    if (now - lastDisplayUpdate > 100) {
      drawSetFinishedScreen(elapsed);
      lastDisplayUpdate = now;
    }

    static unsigned long lastPrint = 0;
    if (now - lastPrint > 1000) {
      unsigned long remaining = (elapsed < restDuration) ? restDuration - elapsed : 0;
      Serial.print("Rest: ");
      Serial.print(remaining / 1000);
      Serial.println("s");
      lastPrint = now;
    }

    if (elapsed >= restDuration) {
      currentState = DETECTING;
      fullReps = 0;
      partialReps = 0;
      calibrationReps = 0;
      calibrationMean = 0;

      calibratedRange = 0;
      partialRepThreshold = 0;
      repCycle.reset();
      lastMotionTime = now;
      lastMotionAngle = angle;
      buzz(1000);
      Serial.println("Rest done: watching for next set");
      drawDetectingScreen();
    }

  } else if (currentState == IDLE) {
    // waiting for power button
  }
}

void loop() {
  const unsigned long now = millis();
  updateVibration(now);
  handleButtons(now);

  if (!deviceOn || restBtnState == REST_IN_SELECTOR ||
      restBtnState == REST_HELD_EXITING) {
    lastTime = now;
    angleInitialized = false;
    repCycle.reset();
    delay(10);
    return;
  }

  updateMotion(now);
  updateSetState(now);
  delay(10);
}
