/*
 * ============================================================================
 *  MONOPHONIC KEYBOARD WITH OCTAVE SHIFTER (Arduino UNO / Nano)
 * ============================================================================
 *  - One full octave of normally-open push buttons (C ... B).
 *  - Pressing a key outputs a square wave (0-5 V, ~50 % duty cycle) at the
 *    frequency of that note.
 *  - GATE output (for the ADSR generator): 5 V while the playing key is held,
 *    0 V when it is released (and while no key is pressed).
 *  - Monophonic: the FIRST key pressed has priority; all other keys are
 *    ignored until that key is released.
 *  - Software debounce (millis()-based, non-blocking).
 *  - 3-position octave shifter (x1, x2, x4) using two push buttons:
 *        UP   -> multiplies the frequency by 2 (maximum x4)
 *        DOWN -> divides the frequency by 2 (minimum x1)
 *
 *  BUTTON WIRING
 *  -------------
 *  The microcontroller's internal pull-up resistors are used (INPUT_PULLUP).
 *  Each button is wired between its pin and GND:
 *      - Not pressed -> pin reads HIGH
 *      - Pressed     -> pin reads LOW
 *  No external resistors are needed.
 *
 *  OUTPUT
 *  ------
 *  The square wave is output on OUTPUT_PIN. The tone() function generates a
 *  50 % duty cycle square wave using Timer2 (Arduino UNO/Nano).
 *  Note: tone() disables PWM on pins 3 and 11 of the UNO.
 * ============================================================================
 */

// ---------------------------------------------------------------------------
//  PIN CONFIGURATION
// ---------------------------------------------------------------------------

// Number of keys (notes) on the keyboard.
// A chromatic octave has 12 notes: C, C#, D, D#, E, F, F#, G, G#, A, A#, B.
// If you only use 11 buttons, set this to 11 and trim the last element of
// NOTE_PINS and BASE_FREQUENCIES.
const uint8_t NUM_NOTES = 12;

// Key pins, in order: C, C#, D, D#, E, F, F#, G, G#, A, A#, B.
const uint8_t NOTE_PINS[NUM_NOTES] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};

// Octave shifter buttons (A0 and A1 work as digital pins).
const uint8_t OCTAVE_UP_PIN   = A0;   // "x2" button (octave up)
const uint8_t OCTAVE_DOWN_PIN = A1;   // "/2" button (octave down)

// Square wave output pin (A2 = digital pin 16 on the UNO).
const uint8_t OUTPUT_PIN = A2;

// Gate output pin (A3 = digital pin 17 on the UNO).
// HIGH (5 V) while a key is held, LOW (0 V) otherwise. Feeds the ADSR block.
const uint8_t GATE_PIN = A3;

// ---------------------------------------------------------------------------
//  NOTE FREQUENCIES
// ---------------------------------------------------------------------------

// Base frequencies (Hz) for octave 4 (C4 = 261.63 Hz ... B4 = 493.88 Hz).
// These correspond to the octave shifter at x1. Stored as float to keep the
// decimals; rounding is done only at the end.
const float BASE_FREQUENCIES[NUM_NOTES] = {
  261.63,   // C
  277.18,   // C#
  293.66,   // D
  311.13,   // D#
  329.63,   // E
  349.23,   // F
  369.99,   // F#
  392.00,   // G
  415.30,   // G#
  440.00,   // A
  466.16,   // A#
  493.88    // B
};

// ---------------------------------------------------------------------------
//  OCTAVE SHIFTER
// ---------------------------------------------------------------------------

// Octave level: 0 -> x1, 1 -> x2, 2 -> x4
const uint8_t OCTAVE_LEVEL_MIN = 0;
const uint8_t OCTAVE_LEVEL_MAX = 2;
uint8_t octaveLevel = 0;              // Starts at x1

// ---------------------------------------------------------------------------
//  DEBOUNCE
// ---------------------------------------------------------------------------

// Time (ms) a reading must remain stable before it is accepted.
// Typical values: 10 to 30 ms. Increase it if your buttons are very noisy.
const unsigned long DEBOUNCE_TIME = 20;

// Holds everything needed to debounce one button.
struct Button {
  uint8_t pin;                        // Pin the button is connected to
  bool stableState;                   // Debounced state (true = pressed)
  bool lastReading;                   // Last raw reading (true = pressed)
  unsigned long lastChangeTime;       // Time of the last raw reading change
};

Button keys[NUM_NOTES];               // One per note
Button octaveUpButton;                // Octave shifter: up
Button octaveDownButton;              // Octave shifter: down

// ---------------------------------------------------------------------------
//  MONOPHONIC KEYBOARD STATE
// ---------------------------------------------------------------------------

// Index of the note currently playing (-1 = none).
int8_t activeNote = -1;

// ===========================================================================
//  HELPER FUNCTIONS
// ===========================================================================

/*
 * Initializes a button: configures the pin with the internal pull-up and
 * resets its debounce state.
 */
void initButton(Button &b, uint8_t pin) {
  b.pin = pin;
  pinMode(pin, INPUT_PULLUP);         // Idle = HIGH, pressed = LOW
  b.stableState = false;              // Assume released at startup
  b.lastReading = false;
  b.lastChangeTime = 0;
}

/*
 * Updates the debounce of one button. Must be called on every loop() pass.
 *
 * How it works:
 *   1. The pin is read (LOW = pressed because of the pull-up).
 *   2. If the raw reading changed since the last call, the timer restarts.
 *   3. If the reading has stayed different from the stable state for more
 *      than DEBOUNCE_TIME ms, it is accepted as the new stable state.
 *
 * Returns true if the stable state CHANGED during this call (valid edge).
 */
bool updateButton(Button &b) {
  bool reading = (digitalRead(b.pin) == LOW);   // true = pressed

  // If the raw reading changed, restart the timer.
  if (reading != b.lastReading) {
    b.lastChangeTime = millis();
    b.lastReading = reading;
  }

  // If the reading has been stable long enough and differs from the accepted
  // state, confirm the change.
  if ((millis() - b.lastChangeTime) >= DEBOUNCE_TIME &&
      reading != b.stableState) {
    b.stableState = reading;
    return true;                                // Confirmed change
  }
  return false;
}

/*
 * Computes the final frequency (Hz) of a note, applying the octave shifter.
 * Multiplier = 2^octaveLevel  ->  x1, x2 or x4.
 */
unsigned int noteFrequency(uint8_t noteIndex) {
  uint8_t multiplier = 1 << octaveLevel;        // 1, 2 or 4
  float f = BASE_FREQUENCIES[noteIndex] * multiplier;
  return (unsigned int)(f + 0.5);               // Round to nearest integer
}

/*
 * Starts (or updates) the square wave for the given note and raises the
 * GATE signal to 5 V (key held).
 */
void playNote(uint8_t noteIndex) {
  tone(OUTPUT_PIN, noteFrequency(noteIndex));
  digitalWrite(GATE_PIN, HIGH);                 // Gate ON while the key is held
}

/*
 * Stops the output signal (pin stays at 0 V) and drops the GATE to 0 V
 * (key released).
 */
void silence() {
  noTone(OUTPUT_PIN);
  digitalWrite(OUTPUT_PIN, LOW);                // Guarantee a low level at rest
  digitalWrite(GATE_PIN, LOW);                  // Gate OFF when the key is released
}

// ===========================================================================
//  SETUP
// ===========================================================================
void setup() {
  // Initialize the note buttons.
  for (uint8_t i = 0; i < NUM_NOTES; i++) {
    initButton(keys[i], NOTE_PINS[i]);
  }

  // Initialize the octave shifter buttons.
  initButton(octaveUpButton, OCTAVE_UP_PIN);
  initButton(octaveDownButton, OCTAVE_DOWN_PIN);

  // Square wave output pin.
  pinMode(OUTPUT_PIN, OUTPUT);
  digitalWrite(OUTPUT_PIN, LOW);

  // Gate output pin, idle at 0 V (no key pressed).
  pinMode(GATE_PIN, OUTPUT);
  digitalWrite(GATE_PIN, LOW);
}

// ===========================================================================
//  MAIN LOOP
// ===========================================================================
void loop() {

  // -------------------------------------------------------------------------
  // 1) Update the debounce of ALL buttons.
  //    Done every pass so each button always has an up-to-date filtered state.
  // -------------------------------------------------------------------------
  for (uint8_t i = 0; i < NUM_NOTES; i++) {
    updateButton(keys[i]);
  }
  bool upChanged   = updateButton(octaveUpButton);
  bool downChanged = updateButton(octaveDownButton);

  // -------------------------------------------------------------------------
  // 2) Octave shifter.
  //    Acts only on the PRESS edge (confirmed change and button pressed), so
  //    a long press changes just one level.
  // -------------------------------------------------------------------------
  bool octaveChanged = false;

  if (upChanged && octaveUpButton.stableState) {
    if (octaveLevel < OCTAVE_LEVEL_MAX) {       // Upper limit: x4
      octaveLevel++;
      octaveChanged = true;
    }
  }

  if (downChanged && octaveDownButton.stableState) {
    if (octaveLevel > OCTAVE_LEVEL_MIN) {       // Lower limit: x1
      octaveLevel--;
      octaveChanged = true;
    }
  }

  // -------------------------------------------------------------------------
  // 3) Monophonic logic (priority to the first key pressed).
  // -------------------------------------------------------------------------
  if (activeNote != -1) {
    // A note is playing: only its own key matters.
    // Any other pressed key is IGNORED.
    if (!keys[activeNote].stableState) {
      activeNote = -1;
      silence();
    } else if (octaveChanged) {
      // The key is still held and the octave shifter moved:
      // update the frequency on the fly.
      playNote(activeNote);
    }
  }

  if (activeNote == -1) {
    // No note playing: look for the first pressed key.
    // If two keys are confirmed in the same cycle, the lowest index wins.
    for (uint8_t i = 0; i < NUM_NOTES; i++) {
      if (keys[i].stableState) {
        activeNote = i;
        playNote(activeNote);
        break;                                  // Take only the first one
      }
    }
  }
}
