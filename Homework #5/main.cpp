#include <Arduino.h>
const uint8_t dataPin = 23;
const uint8_t clockPin = 18;
const uint8_t latchPin = 22;
const uint8_t buzzerPin=19;
const uint8_t diffLedPin = 5;
const uint8_t displayDigits[4] = {25, 26, 27, 33};
const uint8_t displayCount = 4;
const bool COMMON_ANODE = false;
const uint8_t DIGIT_ON = COMMON_ANODE ? HIGH : LOW;
const uint8_t DIGIT_OFF = COMMON_ANODE ? LOW : HIGH;
const uint8_t byteEncodings[16] = {
    0b11111100, 0b01100000, 0b11011010, 0b11110010,
    0b01100110, 0b10110110, 0b10111110, 0b11100000,
    0b11111110, 0b11110110, 0b11101110, 0b00111110,
    0b10011100, 0b01111010, 0b10011110, 0b10001110};
uint8_t displayBuffer[4] = {
    byteEncodings[9], byteEncodings[9],
    byteEncodings[7], byteEncodings[4]};
const uint32_t REFRESH_INTERVAL_MS = 2;
uint32_t lastRefreshMs = 0;
uint8_t currentDigit = 0;
uint32_t lastBlinkMs = 0;
bool isBlinkVisible = true;
bool isShowingHighScore = false;
const uint8_t joystickXPin = 34;
const uint8_t joystickYPin = 35;
const uint8_t joystickSWPin = 32;
const uint32_t JOYSTICK_INTERVAL_MS = 10;
uint32_t lastJoystickReadMs = 0;
uint16_t targetNumber=0;
const int STATE_TARGET=0;
const int STATE_COUNTDOWN=1;
const int STATE_STOPPED=2;
int gameState=STATE_TARGET;
uint16_t currentCounter=9999;
uint32_t lastCountdownMs=0;
uint32_t countdownSpeedMs=1;
int lastButtonState=HIGH;
uint32_t buttonPressStart=0;
uint16_t bestScore=9999;
void writeReg(uint8_t logicalPattern){
    uint8_t pattern = COMMON_ANODE ? static_cast<uint8_t>(~logicalPattern) : logicalPattern;
    digitalWrite(latchPin, LOW);
    for (int i = 7; i >= 0; i--) {
        uint8_t bit = (pattern >> i) & 0x01;
        digitalWrite(clockPin, LOW);
        digitalWrite(dataPin, bit);
        digitalWrite(clockPin, HIGH);
        digitalWrite(clockPin, LOW);
    }
    digitalWrite(latchPin, HIGH);}
void deactivateAllDigits() {
    for (uint8_t i = 0; i < displayCount; i++) {
        digitalWrite(displayDigits[i], DIGIT_OFF);}}
void activateDisplay(uint8_t displayNumber) {
    deactivateAllDigits();
    if (displayNumber < displayCount) {
        digitalWrite(displayDigits[displayNumber], DIGIT_ON);}}
void refreshDisplay(){
    uint32_t now = millis(); 
    if (now - lastRefreshMs < REFRESH_INTERVAL_MS) { return; }
    lastRefreshMs = now;
    if (gameState == STATE_STOPPED && !isShowingHighScore) {
        if (now - lastBlinkMs >= 300) {
            lastBlinkMs = now;
            isBlinkVisible = !isBlinkVisible;}
    } else {
        isBlinkVisible = true;}
    deactivateAllDigits();
    if (!isBlinkVisible) { return; }
    writeReg(displayBuffer[currentDigit]);
    activateDisplay(currentDigit);
    currentDigit = (currentDigit + 1) % displayCount;}
void setDisplayNumber(uint16_t number){
    number %= 10000;
    for(int i=displayCount-1;i>=0;i--){
        if(number>0||i==displayCount-1){
            uint8_t digit=number%10;
            displayBuffer[i]=byteEncodings[digit];
            number/=10;} else{
                displayBuffer[i]=0b00000000;}}
        displayBuffer[1]=displayBuffer[1]|0x01;}
void jocComplet(){
    uint32_t now=millis();
    if(now-lastJoystickReadMs>=JOYSTICK_INTERVAL_MS){
        lastJoystickReadMs=now;
        int yValue=analogRead(joystickYPin);
        int xValue=analogRead(joystickXPin);
        int buttonState=digitalRead(joystickSWPin);
        if(gameState==STATE_TARGET){
            static uint32_t lastSpeed=1;
            if(xValue<1000){countdownSpeedMs=3; analogWrite(diffLedPin, 0);}
            else if(xValue>3000){countdownSpeedMs=1; analogWrite(diffLedPin, 255);}
            else{countdownSpeedMs=2; analogWrite(diffLedPin, 10);}
            if(countdownSpeedMs!=lastSpeed){
                lastSpeed=countdownSpeedMs;
                Serial.print("Dificultate: ");
                if(countdownSpeedMs==3)Serial.println("USOR");
                else if(countdownSpeedMs==1)Serial.println("GREU");
                else Serial.println("NORMAL");
                tone(buzzerPin,2500,50);}}
        if(buttonState==LOW&&lastButtonState==HIGH){
            buttonPressStart=now;
            if(gameState==STATE_COUNTDOWN){
                gameState=STATE_STOPPED;
                int error=abs((int)currentCounter-(int)targetNumber);
                if(error<bestScore){bestScore=error;}
                if(error==0){tone(buzzerPin,2900,600);}
                else if(error<=50){tone(buzzerPin,1500,200);}else if(error<=150){tone(buzzerPin,900,300);}else{tone(buzzerPin,300,400);}
                Serial.println("--- RUNDA TERMINATA ---");
                Serial.print("Tinta: "); Serial.println(targetNumber);
                Serial.print("Oprit la: "); Serial.println(currentCounter);
                Serial.print("Eroare: "); Serial.println(error);
                Serial.println("Da joystick-ul in JOS pentru a reseta!");
                Serial.println("-----------------------");}}
        if(buttonState==LOW){
            if(gameState!=STATE_COUNTDOWN&&(now-buttonPressStart>=300)){
                setDisplayNumber(bestScore);
                isShowingHighScore=true;
            }else{isShowingHighScore=false;}
        }else{isShowingHighScore=false;}
        if(buttonState==HIGH&&lastButtonState==LOW){
            if(gameState==STATE_TARGET)setDisplayNumber(targetNumber);
            if(gameState==STATE_STOPPED)setDisplayNumber(currentCounter);}
        if(gameState==STATE_STOPPED&&yValue<1000){
            gameState=STATE_TARGET;
            targetNumber=random(0,7000);
            setDisplayNumber(targetNumber);}
        if(gameState==STATE_TARGET&&yValue>3000){
            gameState=STATE_COUNTDOWN;
            currentCounter=9999;
            setDisplayNumber(currentCounter);
            lastCountdownMs=now;
            tone(buzzerPin,1900,100);}
        lastButtonState=buttonState;}
    if(gameState==STATE_COUNTDOWN){
        if(now-lastCountdownMs>=countdownSpeedMs){
            lastCountdownMs=now;
            if(currentCounter>0){
                currentCounter--;
                setDisplayNumber(currentCounter);}
            else{
                gameState=STATE_STOPPED;
                int error=abs((int)currentCounter-(int)targetNumber);
                tone(buzzerPin,150,800);
                Serial.println("--- TIMP EXPIRAT ---");
                Serial.print("Tinta: "); Serial.println(targetNumber);
                Serial.print("Oprit la: ");Serial.println(currentCounter);
                Serial.print("Eroare: ");Serial.println(error);
                Serial.println("Da josystickul in jos pentru a reincerca");
                Serial.println("--------------------------------");}}}}
void setup() {
    pinMode(dataPin, OUTPUT);
    pinMode(clockPin, OUTPUT);
    pinMode(latchPin, OUTPUT);
    pinMode(diffLedPin, OUTPUT);
    digitalWrite(dataPin, LOW);
    digitalWrite(clockPin, LOW);
    digitalWrite(latchPin, LOW);
    for (uint8_t i = 0; i < displayCount; i++) {
        pinMode(displayDigits[i], OUTPUT);
        digitalWrite(displayDigits[i], DIGIT_OFF);}
    writeReg(0b00000000);
    pinMode(joystickSWPin, INPUT_PULLUP);
    analogReadResolution(12);
    analogWrite(diffLedPin, 10);
    Serial.begin(115200);
    randomSeed(analogRead(1));
    targetNumber=random(0,7000);
    setDisplayNumber(targetNumber);}
void loop() {refreshDisplay();jocComplet();}