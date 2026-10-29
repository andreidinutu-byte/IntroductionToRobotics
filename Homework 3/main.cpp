#include <Arduino.h>

#define PIN_CLICK 2
#define PIN_FAN_LED 18
#define PIN_POT 34
#define PIN_RGB_R 25
#define PIN_RGB_G 26
#define PIN_RGB_B 27
#define PIN_BUZZER 23
#define THRESH_MEDIUM 1365
#define THRESH_HIGH 2730 //astea sunt ca sa evidentiez
unsigned long lastClick = 0;
unsigned long lastSerialUpdate = 0;
unsigned long lastNotePlayed = 0; //timinguri


bool clickState = false;
bool isAlertActive = false;

#define NOTE_MI 659
#define NOTE_DO 523
#define NOTE_SOLS 784
#define NOTE_SOLJ 392 //notele pe piesa

const int alertMelody[] = {NOTE_MI, NOTE_MI, 0, NOTE_MI, 0, NOTE_DO, NOTE_MI, 0, NOTE_SOLS, 0, 0, NOTE_SOLJ};

const int noteDurations[] = {150, 150, 50, 150, 50, 150, 150, 50, 150, 150, 50, 150}; //durate+ pauze
const int melodyLength = sizeof(alertMelody) / sizeof(alertMelody[0]);

int currentNoteIndex = 0;
bool isPlayingMusic = false;

void setRgbColor(int r, int g, int b) {
    analogWrite(PIN_RGB_R, r);
    analogWrite(PIN_RGB_G, g);
    analogWrite(PIN_RGB_B, b);
} //scurteaza codu

void setup() {
    Serial.begin(115200);
    analogReadResolution(12);

    pinMode(PIN_CLICK, OUTPUT);
    pinMode(PIN_FAN_LED, OUTPUT);
    pinMode(PIN_RGB_R, OUTPUT);
    pinMode(PIN_RGB_G, OUTPUT);
    pinMode(PIN_RGB_B, OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);
}

void loop() {
    unsigned long currentMillis = millis();

    if (currentMillis - lastClick >= 500) {
        lastClick = currentMillis;
        clickState = !clickState;
        digitalWrite(PIN_CLICK,clickState);
    } //clicku

    int potValue = analogRead(PIN_POT);
    int pwmSpeed = map(potValue, 0, 4095, 0, 255);
    analogWrite(PIN_FAN_LED, pwmSpeed); //citire pot

    const char* statusText = "";

    if (potValue < THRESH_MEDIUM) {
        setRgbColor(0, 0, 255); //albastru
        statusText = "LOW (Albastru)";
        isAlertActive = false;
    } 
    else if (potValue < THRESH_HIGH) {
        setRgbColor(255, 255, 0); //galben
        statusText = "MEDIUM (Galben)";
        isAlertActive = false;} 
    else {
        setRgbColor(255, 0, 0); //rosu
        statusText = "HIGH (Rosu)";
        // checku ca trebuie sa cante piesa
        if (!isAlertActive) {
            isAlertActive = true;
            isPlayingMusic = true;
            currentNoteIndex = 0;
            lastNotePlayed = currentMillis;
            
            if (alertMelody[currentNoteIndex] > 0) {
                tone(PIN_BUZZER, alertMelody[currentNoteIndex], noteDurations[currentNoteIndex]);}}}

    // canta piesa
    if (isPlayingMusic) {
        int timeToNextNote = noteDurations[currentNoteIndex] * 1.30; //luam o pauza sa nu se suprapuna printr-un mister
        
        if (currentMillis - lastNotePlayed >= timeToNextNote) {
            noTone(PIN_BUZZER);
            currentNoteIndex++;

            if (currentNoteIndex < melodyLength) {
                lastNotePlayed = currentMillis;
                if (alertMelody[currentNoteIndex] > 0) {
                    tone(PIN_BUZZER, alertMelody[currentNoteIndex], noteDurations[currentNoteIndex]);
                }
            } else {
                isPlayingMusic = false;
            }
        }
    }

    //pt cerinta cu monitor
    if (currentMillis - lastSerialUpdate >= 500) {
        lastSerialUpdate = currentMillis;
        Serial.printf("ADC: %4d | PWM: %3d | Nivel: %s\n", potValue, pwmSpeed, statusText);
    }
}