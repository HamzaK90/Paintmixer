/* ===========================================================================
   PaintMixer — Arduino Mega driver
   ---------------------------------------------------------------------------
   The actuation half of the machine. Takes recipes from the ESP32 and moves
   real liquid:
     - 5 stepper syringe pumps, each tracking how many ml it still holds and
       automatically refilling mid-pour when it runs dry (a 60 ml syringe can
       serve a request larger than itself).
     - Mixer motor via L298N, PWM speed, timed runs.
     - 5 ultrasonic tank-level sensors reported as 0-100% bars.
     - Pump volumes persist in EEPROM, so the machine remembers its state
       across a power cycle instead of assuming full syringes.

   The USB serial test commands (P1 D 10, S, LEVELS, SAVE...) stay live at all
   times and were how every pump was calibrated. Set DEBUG 1 for verbose logs.

   PORTS:  Serial USB @115200   |   Serial1 to ESP32 @9600

   Message reference ....... docs/protocol.md  (MIX / MOTOR / LEVELS? / STATUS / STAGE
                             and the full USB command list)
   Wiring and pinout ....... docs/hardware.md
   Pump calibration ........ docs/calibration.md  (STEPS_PER_ML)
=========================================================================== */

#include <EEPROM.h>

// ----------------------------- CONFIG --------------------------------------
#define DEBUG 0              // 1 = also print human-readable debug on USB

#define NUM_PUMPS        5
#define STEPS_PER_ML     223
#define SYRINGE_CAPACITY 60.0
#define MIN_VOLUME       5.0
#define VOL_DECIMALS     3    // decimal places used when logging/reporting pump ml

#define EEPROM_MAGIC_ADDR 0           // 1 byte: marker that EEPROM has valid data
#define EEPROM_DATA_ADDR  4           // 5 floats start here

int pulseHigh = 500, pulseLow = 500;

int pumpPins[NUM_PUMPS][2] = {
  {3,4},{5,6},{7,8},{9,10},{11,12}    // C,M,Y,K,W  PUL,DIR
};

// mixer (L298N) — your tested wiring
int MIX_IN1 = 24, MIX_IN2 = 26, MIX_ENA = 44;

int sonicPins[NUM_PUMPS][2] = {
  {30,31},{32,33},{34,35},{36,37},{38,39}   // TRIG,ECHO
};
float FULL_CM[NUM_PUMPS]  = { 9.0, 9.0, 9.0, 9.0, 9.0 };
float EMPTY_CM[NUM_PUMPS] = {12.5,12.5,12.5,12.5,12.5};

const char* pumpNames[NUM_PUMPS] = {"Cyan","Magenta","Yellow","Black","White"};
float currentVolume[NUM_PUMPS] = {20,20,20,20,20};   // overwritten by EEPROM if present
// ----------------------------- EEPROM --------------------------------------
const byte MAGIC = 0xA7;

void saveVolumes() {
  EEPROM.update(EEPROM_MAGIC_ADDR, MAGIC);
  for (int i=0;i<NUM_PUMPS;i++)
    EEPROM.put(EEPROM_DATA_ADDR + i*sizeof(float), currentVolume[i]);
#if DEBUG
  Serial.println(F("[EEPROM] volumes saved"));
#endif
}

void loadVolumes() {
  if (EEPROM.read(EEPROM_MAGIC_ADDR) != MAGIC) {
#if DEBUG
    Serial.println(F("[EEPROM] no saved data, using defaults. Use SET then SAVE."));
#endif
    return;
  }
  for (int i=0;i<NUM_PUMPS;i++)
    EEPROM.get(EEPROM_DATA_ADDR + i*sizeof(float), currentVolume[i]);
#if DEBUG
  Serial.println(F("[EEPROM] volumes loaded:"));
  for (int i=0;i<NUM_PUMPS;i++){ Serial.print("  "); Serial.print(pumpNames[i]); Serial.print(": "); Serial.print(currentVolume[i],VOL_DECIMALS); Serial.println("ml"); }
#endif
}

// ----------------------------- SETUP ---------------------------------------
void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);                 // to ESP32

  for (int i=0;i<NUM_PUMPS;i++){
    pinMode(pumpPins[i][0],OUTPUT); pinMode(pumpPins[i][1],OUTPUT);
    pinMode(sonicPins[i][0],OUTPUT); pinMode(sonicPins[i][1],INPUT);
  }
  pinMode(MIX_IN1,OUTPUT); pinMode(MIX_IN2,OUTPUT); pinMode(MIX_ENA,OUTPUT);
  mixerOff();

  loadVolumes();                       // restore where we left off

#if DEBUG
  Serial.println(F("=== PaintMixer Mega FINAL ready ==="));
  Serial.println(F("USB test: P1 D 10 | P1 F 20 | P1 SET 60 | S | LEVELS | MIX 200 5 | SAVE | LOAD"));
#endif
  sendStage("Ready");
}

// --------------------------- MOTOR CORE ------------------------------------
void runMotor(int pump, long steps, bool dir){
  digitalWrite(pumpPins[pump][1], dir);
  delayMicroseconds(10);
  for (long i=0;i<steps;i++){
    digitalWrite(pumpPins[pump][0],HIGH); delayMicroseconds(pulseHigh);
    digitalWrite(pumpPins[pump][0],LOW);  delayMicroseconds(pulseLow);
  }
}
void motorDispense(int p,float ml){ long s=(long)(ml*STEPS_PER_ML); if(s>0) runMotor(p,s,HIGH); }
void motorFill   (int p,float ml){ long s=(long)(ml*STEPS_PER_ML); if(s>0) runMotor(p,s,LOW);  }

void refillToFull(int p){
  float need = SYRINGE_CAPACITY - currentVolume[p];
  if (need<=0.001) return;
#if DEBUG
  Serial.print(F("  -> refilling ")); Serial.print(pumpNames[p]); Serial.print(F(" by ")); Serial.print(need,VOL_DECIMALS); Serial.println("ml");
#endif
  motorFill(p,need); currentVolume[p]=SYRINGE_CAPACITY;
}

// dispense any amount, auto-refill, never below MIN_VOLUME
void dispenseAuto(int p,float ml){
  if (ml<=0) return;
  float remaining = ml;
  while (remaining>0.001){
    float usable = currentVolume[p]-MIN_VOLUME;
    if (usable<0.001){ refillToFull(p); usable=currentVolume[p]-MIN_VOLUME; }
    float amt = (remaining<usable)?remaining:usable;
    motorDispense(p,amt); currentVolume[p]-=amt; remaining-=amt;
    if (remaining>0.001) refillToFull(p);
  }
  saveVolumes();                       // persist after the operation
}

void fillManual(int p,float ml){
  if (ml<=0) return;
  if (currentVolume[p]+ml>SYRINGE_CAPACITY){ ml=SYRINGE_CAPACITY-currentVolume[p]; if(ml<=0.001) return; }
  motorFill(p,ml); currentVolume[p]+=ml;
  saveVolumes();
}

// run a full recipe in sequence, with stage updates to the screen
void runRecipe(float c,float m,float y,float k,float w){
  float vals[5]={c,m,y,k,w};
  for (int i=0;i<5;i++){
    if (vals[i] > 0.0001){
      sendStage(String("Dispensing ")+pumpNames[i]);
      dispenseAuto(i, vals[i]);        // saves inside
    }
  }
  sendStage("Done - press MIX");
}

// ----------------------------- MIXER ---------------------------------------
void mixerOn(int sp){ sp=constrain(sp,0,255); digitalWrite(MIX_IN1,HIGH); digitalWrite(MIX_IN2,LOW); analogWrite(MIX_ENA,sp); }
void mixerOff(){ digitalWrite(MIX_IN1,LOW); digitalWrite(MIX_IN2,LOW); analogWrite(MIX_ENA,0); }
void mixerTimed(int sp,int sec){ sendStage("Mixing..."); mixerOn(sp); delay((long)sec*1000); mixerOff(); sendStage("Mix complete"); }

// --------------------------- ULTRASONIC ------------------------------------
float readDistance(int p){
  digitalWrite(sonicPins[p][0],LOW); delayMicroseconds(2);
  digitalWrite(sonicPins[p][0],HIGH); delayMicroseconds(10);
  digitalWrite(sonicPins[p][0],LOW);
  long d=pulseIn(sonicPins[p][1],HIGH,30000);
  if(d==0) return -1;
  return d*0.0343/2.0;
}
// tank bar value 0-100 (the screen bar needs an integer)
int tankPercent(int p){
  float d=readDistance(p);
  if(d<0) return 0;
  float span=EMPTY_CM[p]-FULL_CM[p]; if(span<=0) return 0;
  float pct=(EMPTY_CM[p]-d)/span*100.0;
  if(pct<0)pct=0; if(pct>100)pct=100;
  return (int)(pct+0.5);
}

// --------------------------- REPORTING -------------------------------------
//  STATUS:tank,tank,tank,tank,tank;pumpML,pumpML,pumpML,pumpML,pumpML
//  tanks  = integer 0-100 (bars)
//  pumps  = ml with decimals, NOT rounded (the percent text fields show ml)
void sendStatus(){
  String s="STATUS:";
  for (int i=0;i<5;i++){ s+=String(tankPercent(i)); if(i<4)s+=","; }
  s+=";";
  for (int i=0;i<5;i++){ s+=String(currentVolume[i],VOL_DECIMALS); if(i<4)s+=","; }
  Serial1.println(s);
#if DEBUG
  Serial.println(s);
#endif
}
void sendStage(const String& t){
  Serial1.println("STAGE:"+t);
#if DEBUG
  Serial.println("STAGE:"+t);
#endif
}

// USB human-readable level dump
void readAllLevels(){
  Serial.println(F("--- Tank levels ---"));
  for (int i=0;i<5;i++){
    float d=readDistance(i);
    Serial.print("  "); Serial.print(pumpNames[i]); Serial.print(": ");
    if(d<0) Serial.println("no echo");
    else { Serial.print(d,2); Serial.print("cm  "); Serial.print(tankPercent(i)); Serial.println("%"); }
    delay(40);
  }
}
void showAll(){
  Serial.println(F("--- Syringe volumes ---"));
  for (int i=0;i<5;i++){ Serial.print("  "); Serial.print(pumpNames[i]); Serial.print(": "); Serial.print(currentVolume[i],VOL_DECIMALS); Serial.println("ml"); }
}

// --------------------------- COMMAND PARSER --------------------------------
void handleCommand(String in){
  in.trim();
  if (in.length()==0) return;

  // ---- ESP32 protocol (case-sensitive prefixes) ----
  if (in.startsWith("MIX:")){
    String b=in.substring(4); float v[5]={0,0,0,0,0}; int idx=0,start=0;
    for (int i=0;i<=(int)b.length() && idx<5;i++)
      if (i==(int)b.length()||b[i]==','){ v[idx++]=b.substring(start,i).toFloat(); start=i+1; }
    runRecipe(v[0],v[1],v[2],v[3],v[4]);
    sendStatus();
    return;
  }
  if (in.startsWith("MOTOR:")){
    String b=in.substring(6); int comma=b.indexOf(',');
    int sp=(comma<0)?b.toInt():b.substring(0,comma).toInt();
    int sec=(comma<0)?10:b.substring(comma+1).toInt();
    mixerTimed(sp,sec);
    return;
  }
  if (in=="LEVELS?"){ sendStatus(); return; }

  // ---- USB manual commands ----
  String u=in; u.toUpperCase();
  if (u=="S"){ showAll(); return; }
  if (u=="LEVELS"){ readAllLevels(); return; }
  if (u=="MIXOFF"){ mixerOff(); Serial.println("Mixer OFF"); return; }
  if (u=="SAVE"){ saveVolumes(); return; }
  if (u=="LOAD"){ loadVolumes(); return; }
  if (u=="R"){ for(int i=0;i<5;i++) currentVolume[i]=0; saveVolumes(); Serial.println("reset+saved"); return; }
  if (u.startsWith("MIX ")){ String r=u.substring(4); int sp=r.indexOf(' '); if(sp>0) mixerTimed(r.substring(0,sp).toInt(), r.substring(sp+1).toInt()); return; }
  if (u.startsWith("MIXON ")){ mixerOn(u.substring(6).toInt()); Serial.println("Mixer ON"); return; }

  if (u.startsWith("P")){
    int n=u.substring(1,2).toInt(); if(n<1||n>5){Serial.println("bad pump");return;} int p=n-1;
    int sp=u.indexOf(' '); if(sp<0){Serial.println("bad cmd");return;}
    String r=u.substring(sp+1); r.trim();
    if (r.startsWith("D ")) dispenseAuto(p, r.substring(2).toFloat());
    else if (r.startsWith("F ")) fillManual(p, r.substring(2).toFloat());
    else if (r.startsWith("SET ")){ currentVolume[p]=r.substring(4).toFloat(); saveVolumes(); Serial.print("set+saved "); Serial.println(currentVolume[p],VOL_DECIMALS); }
    else Serial.println("unknown pump cmd");
    return;
  }
  Serial.println("Unknown command");
}

// ----------------------------- LOOP ----------------------------------------
String s1="", s0="";
void loop(){
  // from ESP32
  while (Serial1.available()){
    char c=Serial1.read();
    if (c=='\n'){ handleCommand(s1); s1=""; }
    else if (c!='\r'){ s1+=c; if(s1.length()>120) s1=""; }
  }
  // from USB (manual)
  while (Serial.available()){
    char c=Serial.read();
    if (c=='\n'){ handleCommand(s0); s0=""; }
    else if (c!='\r'){ s0+=c; if(s0.length()>120) s0=""; }
  }
}
