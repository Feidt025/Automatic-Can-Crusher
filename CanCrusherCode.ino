// Can crusher - Dual-function buttons (Tap = full timed stroke, Hold = slow jog)
//
// Button 1 (D2): Tap = Auto Right (Crush) | Hold = Slow Right
// Button 2 (D4): Tap = Auto Left (Retract)| Hold = Slow Left
// Pressing either button during an auto stroke immediately stops the motors.
//
// WIRING:
// L293D pins 1 and 9 (enable) -> D5
// L293D pins 2 and 10 (IN1)   -> D6
// L293D pins 7 and 15 (IN2)   -> D7

// ---- Pins ----
const int BTN_RIGHT_PIN = 2;   // Button 1 (Right / Crush), other side to GND
const int BTN_LEFT_PIN  = 4;   // Button 2 (Left / Retract), other side to GND
const int LED_RED_PIN   = 10;  // Red LED + 220 ohm resistor to GND
const int LED_GREEN_PIN = 11;  // Green LED (Watchdog) + 220 ohm resistor to GND
const int EN_PIN        = 5;   // L293D pins 1 and 9 (enable, PWM pin)
const int IN1_PIN       = 6;   // L293D pins 2 and 10
const int IN2_PIN       = 7;   // L293D pins 7 and 15

// ---- Settings (tune these) ----
const unsigned long RIGHT_TIME_MS      = 45000UL; // Auto-run time for Right (45 s)
const unsigned long LEFT_TIME_MS       = 45000UL; // Auto-run time for Left (45 s)
const unsigned long HOLD_DELAY_MS      = 400;     // Hold longer than this to enter slow jog mode
const unsigned long RAMP_TIME_MS       = 800;     // Soft start duration for auto strokes
const unsigned long WATCHDOG_ON_MS     = 250;     // Watchdog LED ON time (1/4 sec)
const unsigned long WATCHDOG_OFF_MS    = 750;     // Watchdog LED OFF time (3/4 sec)
const int START_PWM                    = 110;     // Starting PWM for soft ramp (0-255)
const int SLOW_PWM                     = 140;     // Speed when holding for slow jog (0-255)

// ---- Watchdog State ----
unsigned long watchdogTimer = 0;
bool watchdogState = false;

void motorBrake() {
  digitalWrite(IN1_PIN, LOW);
  digitalWrite(IN2_PIN, LOW);
  digitalWrite(EN_PIN, HIGH);
}

void motorRight(int pwm) {
  digitalWrite(IN1_PIN, HIGH);
  digitalWrite(IN2_PIN, LOW);
  analogWrite(EN_PIN, pwm);
}

void motorLeft(int pwm) {
  digitalWrite(IN1_PIN, LOW);
  digitalWrite(IN2_PIN, HIGH);
  analogWrite(EN_PIN, pwm);
}

// Resets and starts the watchdog flash immediately when entering idle
void startWatchdog() {
  digitalWrite(LED_RED_PIN, LOW);
  watchdogState = true;
  digitalWrite(LED_GREEN_PIN, HIGH);
  watchdogTimer = millis();
}

// Updates the 250ms ON / 750ms OFF blink while waiting in loop()
void updateWatchdog() {
  unsigned long now = millis();
  if (watchdogState && (now - watchdogTimer >= WATCHDOG_ON_MS)) {
    watchdogState = false;
    digitalWrite(LED_GREEN_PIN, LOW);
    watchdogTimer = now;
  } else if (!watchdogState && (now - watchdogTimer >= WATCHDOG_OFF_MS)) {
    watchdogState = true;
    digitalWrite(LED_GREEN_PIN, HIGH);
    watchdogTimer = now;
  }
}

void runAutoStroke(bool goRight) {
  unsigned long duration = goRight ? RIGHT_TIME_MS : LEFT_TIME_MS;
  unsigned long start = millis();

  digitalWrite(LED_GREEN_PIN, LOW); // Stop watchdog flash while running
  digitalWrite(LED_RED_PIN, HIGH);  // Solid red LED during movement

  while (millis() - start < duration) {
    unsigned long t = millis() - start;

    // Soft start ramp
    int pwm = 255;
    if (t < RAMP_TIME_MS) {
      pwm = (int)map((long)t, 0, (long)RAMP_TIME_MS, START_PWM, 255);
    }

    if (goRight) {
      motorRight(pwm);
    } else {
      motorLeft(pwm);
    }

    // Emergency stop: pressing EITHER button after 300ms stops the cycle
    if (t > 300 && (digitalRead(BTN_RIGHT_PIN) == LOW || digitalRead(BTN_LEFT_PIN) == LOW)) {
      delay(30);
      if (digitalRead(BTN_RIGHT_PIN) == LOW || digitalRead(BTN_LEFT_PIN) == LOW) {
        break;
      }
    }
  }

  motorBrake();

  // Wait for both buttons to be released so an emergency stop doesn't trigger a new move
  while (digitalRead(BTN_RIGHT_PIN) == LOW || digitalRead(BTN_LEFT_PIN) == LOW) {
  }
  delay(50);

  startWatchdog(); // Return to watchdog flash state
}

void handleButton(int btnPin, bool goRight) {
  delay(30); // Debounce
  if (digitalRead(btnPin) != LOW) return;

  // Stop watchdog immediately upon button press
  digitalWrite(LED_GREEN_PIN, LOW);

  unsigned long pressStart = millis();

  // Wait to see if user releases early (tap) or keeps holding (slow jog)
  while (digitalRead(btnPin) == LOW) {
    if (millis() - pressStart >= HOLD_DELAY_MS) {
      // Threshold passed: enter slow jog mode until released
      digitalWrite(LED_RED_PIN, HIGH); // Solid red LED during slow jog
      while (digitalRead(btnPin) == LOW) {
        if (goRight) {
          motorRight(SLOW_PWM);
        } else {
          motorLeft(SLOW_PWM);
        }
      }
      motorBrake();
      delay(50);
      startWatchdog(); // Return to watchdog flash state
      return;          // Exit without triggering auto stroke
    }
  }

  // Released before HOLD_DELAY_MS: execute full auto stroke
  runAutoStroke(goRight);
}

void setup() {
  pinMode(BTN_RIGHT_PIN, INPUT_PULLUP);
  pinMode(BTN_LEFT_PIN, INPUT_PULLUP);
  pinMode(LED_RED_PIN, OUTPUT);
  pinMode(LED_GREEN_PIN, OUTPUT);
  pinMode(EN_PIN, OUTPUT);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);

  motorBrake();
  startWatchdog(); // Begin watchdog flash on power-up
}

void loop() {
  updateWatchdog();

  // Check Right Button (only if Left isn't pressed)
  if (digitalRead(BTN_RIGHT_PIN) == LOW && digitalRead(BTN_LEFT_PIN) == HIGH) {
    handleButton(BTN_RIGHT_PIN, true);
  }

  // Check Left Button (only if Right isn't pressed)
  if (digitalRead(BTN_LEFT_PIN) == LOW && digitalRead(BTN_RIGHT_PIN) == HIGH) {
    handleButton(BTN_LEFT_PIN, false);
  }
}
