/*
 * Dynamic Electronic Braille Cell Display Node — ESP32 Firmware
 * Course: 21GNP301L - Community Connect
 * Team: K.K. Riya (RA2411004020102), J Vishva (RA2411004020107),
 *       S Padma Shree (RA2411004020111), Tharun D (RA2411004020112)
 * Mentor: Dr. Shunmugathammal M (Dept. of ECE, SRMIST Ramapuram)
 *
 * Synthesized from the hardware architecture, channel mapping, pulse timing,
 * calibration arrays, and state machine documented in BRAILLE_REPORT.pdf.
 */

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <BluetoothSerial.h>

// I2C & PCA9685 Configuration
#define I2C_SDA_PIN          21
#define I2C_SCL_PIN          22
#define I2C_CLOCK_HZ         100000
#define PCA9685_I2C_ADDR     0x40
#define PCA9685_OSC_HZ       25000000
#define SERVO_PWM_FREQ_HZ    50

// Timing & FIFO Queue Constants
#define HOLD_DURATION_MS     2000
#define CLEAR_SETTLE_MS      120
#define FIFO_CAPACITY        128

Adafruit_PWMServoDriver pwm(PCA9685_I2C_ADDR);
BluetoothSerial SerialBT;

// Logical Dots 1..6 -> Physical PCA9685 Channels {0, 1, 2, 5, 3, 4}
const uint8_t SERVO_CHANNELS[6] = {0, 1, 2, 5, 3, 4};

// Per-dot calibration arrays (12-bit PCA9685 counts @ 50 Hz: ~4.8828 us/tick)
// 205 counts (~1.0 ms) = 0 deg (flush 0.0 mm), 307 counts (~1.5 ms) = 90 deg (0.8-1.0 mm raised)
bool reverseDir[6]     = {false, false, false, true, true, true};
uint16_t downPulse[6]  = {205, 205, 205, 205, 205, 205};
uint16_t upPulse[6]    = {307, 307, 307, 307, 307, 307};

// Non-blocking FIFO ring buffer
char fifoQueue[FIFO_CAPACITY];
volatile uint16_t fifoHead = 0;
volatile uint16_t fifoTail = 0;

// Deterministic State Machine
enum CellState {
    STATE_IDLE,
    STATE_CHARACTER_RECEIVED,
    STATE_TRANSLATING,
    STATE_ACTUATING,
    STATE_HOLDING,
    STATE_CLEARING
};

CellState currentState = STATE_IDLE;
char activeChar = ' ';
uint8_t activeMask = 0x00;
uint32_t stateTimestampMs = 0;

// Grade-1 Braille 6-bit Lookup Table (Bit 0 = Dot 1 ... Bit 5 = Dot 6)
const uint8_t BRAILLE_LETTERS[26] = {
    0x01, // A: 1
    0x03, // B: 1,2
    0x09, // C: 1,4
    0x19, // D: 1,4,5
    0x11, // E: 1,5
    0x0B, // F: 1,2,4
    0x1B, // G: 1,2,4,5
    0x13, // H: 1,2,5
    0x0A, // I: 2,4
    0x1A, // J: 2,4,5
    0x05, // K: 1,3
    0x07, // L: 1,2,3
    0x0D, // M: 1,3,4
    0x1D, // N: 1,3,4,5
    0x15, // O: 1,3,5
    0x0F, // P: 1,2,3,4
    0x1F, // Q: 1,2,3,4,5
    0x17, // R: 1,2,3,5
    0x0E, // S: 2,3,4
    0x1E, // T: 2,3,4,5
    0x25, // U: 1,3,6
    0x27, // V: 1,2,3,6
    0x3A, // W: 2,4,5,6
    0x2D, // X: 1,3,4,6
    0x3D, // Y: 1,3,4,5,6
    0x35  // Z: 1,3,5,6
};

// Digits 0..9 (Standard Braille A-J numeric dot matrices)
const uint8_t BRAILLE_DIGITS[10] = {
    0x1A, // 0 (J)
    0x01, // 1 (A)
    0x03, // 2 (B)
    0x09, // 3 (C)
    0x19, // 4 (D)
    0x11, // 5 (E)
    0x0B, // 6 (F)
    0x1B, // 7 (G)
    0x13, // 8 (H)
    0x0A  // 9 (I)
};

bool fifoPush(char c) {
    uint16_t next = (fifoHead + 1) % FIFO_CAPACITY;
    if (next == fifoTail) return false;
    fifoQueue[fifoHead] = c;
    fifoHead = next;
    return true;
}

bool fifoPop(char &c) {
    if (fifoHead == fifoTail) return false;
    c = fifoQueue[fifoTail];
    fifoTail = (fifoTail + 1) % FIFO_CAPACITY;
    return true;
}

uint8_t lookupBrailleMask(char ch) {
    if (ch >= 'a' && ch <= 'z') {
        ch = ch - 'a' + 'A';
    }
    if (ch >= 'A' && ch <= 'Z') {
        return BRAILLE_LETTERS[ch - 'A'];
    }
    if (ch >= '0' && ch <= '9') {
        return BRAILLE_DIGITS[ch - '0'];
    }
    switch (ch) {
        case '.':  return 0x32; // Dots 2,5,6
        case ',':  return 0x02; // Dot 2
        case ';':  return 0x06; // Dots 2,3
        case ':':  return 0x12; // Dots 2,5
        case '?':  return 0x26; // Dots 2,3,6
        case '!':  return 0x16; // Dots 2,3,5
        case '-':  return 0x24; // Dots 3,6
        case '\'': return 0x04; // Dot 3
        case ' ':  return 0x00; // Clear cell
        default:   return 0x00;
    }
}

void applyDotMask(uint8_t mask) {
    for (uint8_t i = 0; i < 6; i++) {
        bool isRaised = (mask >> i) & 0x01;
        uint16_t pulse = reverseDir[i]
            ? (isRaised ? downPulse[i] : upPulse[i])
            : (isRaised ? upPulse[i] : downPulse[i]);
        pwm.setPWM(SERVO_CHANNELS[i], 0, pulse);
    }
}

void clearCell() {
    applyDotMask(0x00);
}

void ingestStream(Stream &port) {
    while (port.available() > 0) {
        char c = (char)port.read();
        if (c == '\r' || c == '\n') continue;
        // Support '?' calibration trigger ('~' clears cell immediately)
        if (c == '~') {
            fifoHead = fifoTail = 0;
            clearCell();
            currentState = STATE_IDLE;
            Serial.println("[CAL] Cell cleared to 0 deg baseline.");
            continue;
        }
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == ' ' ||
            c == '.' || c == ',' || c == ';' || c == ':' ||
            c == '?' || c == '!' || c == '-' || c == '\'') {
            fifoPush(c);
        }
    }
}

void setup() {
    Serial.begin(115200);
    SerialBT.begin("Braille_Cell_Node");

    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.setClock(I2C_CLOCK_HZ);

    pwm.begin();
    pwm.setOscillatorFrequency(PCA9685_OSC_HZ);
    pwm.setPWMFreq(SERVO_PWM_FREQ_HZ);
    delay(20);

    clearCell();
    Serial.println("ELECTRONIC BRAILLE - READY");
}

void loop() {
    ingestStream(Serial);
    ingestStream(SerialBT);

    uint32_t nowMs = millis();

    switch (currentState) {
        case STATE_IDLE:
            if (fifoPop(activeChar)) {
                currentState = STATE_CHARACTER_RECEIVED;
            }
            break;

        case STATE_CHARACTER_RECEIVED:
            if (activeChar >= 'a' && activeChar <= 'z') {
                activeChar = activeChar - 'a' + 'A';
            }
            currentState = STATE_TRANSLATING;
            break;

        case STATE_TRANSLATING:
            activeMask = lookupBrailleMask(activeChar);
            currentState = STATE_ACTUATING;
            break;

        case STATE_ACTUATING:
            applyDotMask(activeMask);
            Serial.printf("[BRAILLE] Char: '%c' | Mask: 0x%02X | Dots: ", activeChar, activeMask);
            for (uint8_t i = 0; i < 6; i++) {
                if ((activeMask >> i) & 0x01) Serial.print(i + 1);
            }
            if (activeMask == 0x00) Serial.print("NONE (CLEAR)");
            Serial.println();

            stateTimestampMs = nowMs;
            currentState = (activeChar == ' ') ? STATE_CLEARING : STATE_HOLDING;
            break;

        case STATE_HOLDING:
            if (nowMs - stateTimestampMs >= HOLD_DURATION_MS) {
                clearCell();
                stateTimestampMs = nowMs;
                currentState = STATE_CLEARING;
            }
            break;

        case STATE_CLEARING:
            if (nowMs - stateTimestampMs >= CLEAR_SETTLE_MS) {
                currentState = STATE_IDLE;
            }
            break;
    }
}
