#include <Arduino.h>
const int pinbuton=21;
const int pinled=18;
const int ledintern=2;
enum Lampa{
  MODE_OFF,
  MODE_DIM,
  MODE_FULL,
  MODE_BLINK,
  MODE_SOS};
Lampa currentMode = MODE_OFF;
//aici cod ca la lab pt a nu da rateuri butonul
int lastButtonState=HIGH;
int buttonState=HIGH;
unsigned long lastDebounceTime=0;
const unsigned long debounceDelay=50;
bool isPressed=false;
//checkpoint 2
unsigned long lastblinktime=0;
unsigned long lastheartbeattime=0;
bool blinkstate=false;
bool heartbeatstate=false;
//checkpoint 3
unsigned long starttime=0;
bool longpress=false;
//checkpoint 4
volatile bool intrerupere=false;
bool proceseaza=false;
//bonus A
int clickcount=0;
unsigned long firstrelease=0;
const unsigned long doubleclicktime=350;
//bonus B
const int SOS[]={200,200,200,200,200,600,600,200,600,600,200,600,600,200,200,200,200,1400};
const int lungimeSOS=18;
int indexsos=0;
int lastindexsos=-1;
unsigned long lastsostime=0;
void updatebutton(unsigned long now);
void updateLamp(unsigned long now);
void updateheartbeat(unsigned long now);
void blink(int pin,unsigned long now, unsigned long &lasttime, bool &state);
void onpress(unsigned long now);
void onrelease(unsigned long now);
void aratasos(unsigned long now);
void IRAM_ATTR buttoninterrupt(){
  intrerupere=true;
}
void setup(){
  Serial.begin(115200);
  pinMode(pinbuton, INPUT_PULLUP);
  pinMode(pinled,OUTPUT);
  pinMode(ledintern,OUTPUT);
  attachInterrupt(digitalPinToInterrupt(pinbuton),buttoninterrupt,FALLING);
  analogWrite(pinled,0);
  Serial.println("a dat boot pe mod 0 \n");}

void loop(){
  unsigned long now= millis();
  updatebutton(now);
  updateLamp(now);
  updateheartbeat(now);}
void updatebutton(unsigned long now){
  if(intrerupere&&!proceseaza){
    intrerupere=false;
    proceseaza=true;}
  if(proceseaza==true){
    if(clickcount==1 && !isPressed && (now - firstrelease>doubleclicktime)){
      currentMode=(Lampa)((currentMode+1)%5);
      Serial.print(" single click pe pozitia ");
      Serial.println(currentMode);
      indexsos=0;
      lastsostime=now;
      lastindexsos=-1;
      clickcount=0;
      proceseaza=false;}
    int reading =digitalRead(pinbuton);
    if(reading!=lastButtonState){
      lastDebounceTime=now;}
    if((now-lastDebounceTime) > debounceDelay){
      if(reading!=buttonState){
        buttonState=reading;
        if(buttonState==LOW){
          // starttime=now;
          // longpress=false;
          // isPressed=true;}
          onpress(now);}
        else if(buttonState==HIGH && isPressed==true){
          onrelease(now);}}
          // isPressed=false;
          // if(!longpress){
          
          //   currentMode=(Lampa)((currentMode+1)%4);
          //   Serial.print("modul actual: ");
          //   Serial.println(currentMode);
          //   updateLamp(now);}}}
          if(buttonState==LOW && !longpress){
            unsigned long durata = now-starttime;
            if(durata>=1000){
              longpress=true;
              currentMode=MODE_OFF;
              clickcount=0;
              Serial.println("ai apasat lung am pus pe 0");}
            }
          }
    lastButtonState=reading;}}
void onpress(unsigned long now){
  isPressed=true;
  starttime=now;
  longpress=false;}
void onrelease(unsigned long now){
  isPressed=false;
  if(!longpress){
    clickcount++;
    if(clickcount==1){
      firstrelease=now;}
    else if(clickcount==2){
      currentMode=MODE_FULL;
      Serial.println("dublu click aprinsa full 2");
      clickcount=0;
      proceseaza=false;}}
  else {proceseaza=false;}
  // if(!longpress){
  //   currentMode=(Lampa)((currentMode+1)%4);
  //   Serial.print("am schimbat dupa apasare scurta pe poz");
  //   Serial.println(currentMode);}
  //   proceseaza=false;
}
void updateLamp(unsigned long now){
  switch(currentMode){
    case MODE_OFF: analogWrite(pinled,0);break;
    case MODE_DIM: analogWrite(pinled,65);break;
    case MODE_FULL: analogWrite(pinled,255);break;
    case MODE_BLINK: blink(pinled,now,lastblinktime,blinkstate);break;
    case MODE_SOS: aratasos(now);break;}}
  void updateheartbeat(unsigned long now){
    blink(ledintern,now,lastheartbeattime,heartbeatstate);}
  void blink(int pin,unsigned long now, unsigned long &lasttime, bool &state){
    if(now-lasttime >= 500){
      lasttime=now;
      state=!state;
      analogWrite(pin,state ? 255 : 0);
    }
  }
void aratasos(unsigned long now){
  unsigned long durata=SOS[indexsos];
  if(indexsos!=lastindexsos){
    lastindexsos=indexsos;
    if(indexsos%2==0){
      analogWrite(pinled,255);}
    else{
      analogWrite(pinled,0);}}
  if(now-lastsostime>=durata){
    lastsostime=now;
    indexsos=(indexsos+1)%lungimeSOS;}}