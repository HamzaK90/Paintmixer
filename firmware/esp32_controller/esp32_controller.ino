/* ===========================================================================
   PaintMixer — ESP32 controller
   ---------------------------------------------------------------------------
   The user-facing half of the machine. Three jobs:
     1. Hosts the WiFi access point "PaintMixer" and serves the web app from
        LittleFS (data/), so the whole system works with no router and no
        internet — the phone IS the UI.
     2. Receives the solved recipe over HTTP and forwards it to the Arduino
        Mega over UART.
     3. Drives the Nextion touchscreen (stage text, progress, tank bars, pump
        readouts) and reads its hardware MIX button.

   PC_TEST = true turns the USB Serial Monitor into a fake Mega, so the screen
   and the web app can be exercised on a desk with no Mega attached.

   Talks to the Nextion with plain Serial2 writes — NOT EasyNextionLibrary,
   whose NextionListen() crashes when WiFi is active. See docs/lessons-learned.md.

   PORTS: Serial USB @115200 | Serial1 Mega(RX14,TX27) @9600 | Serial2 Nextion(16,17) @9600
   Nextion MIX button Touch Release Event:  printh 23 01 FF FF FF
   Nextion components: stage, progBar, cBar..wBar, cPer..wPer
   Libraries: WiFi.h, WebServer.h, LittleFS.h (all in the ESP32 core)

   Message reference ....... docs/protocol.md
   Flashing (incl. LittleFS) docs/build-and-flash.md
   Wiring and pinout ....... docs/hardware.md
=========================================================================== */

#define PC_TEST false     // true = bench test (Serial Monitor = fake Mega) | false = final

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>

const char* AP_SSID = "PaintMixer";
const char* AP_PASS = "mixmixer";

#define MEGA_RX 14
#define MEGA_TX 27
#define MIX_SPEED   150
#define MIX_SECONDS 5

WebServer server(80);

// ---------------------------------------------------------------------------
//  NEXTION WRITE (proven method)
// ---------------------------------------------------------------------------
void nex(String cmd){
  Serial2.print(cmd);
  Serial2.write(0xFF); Serial2.write(0xFF); Serial2.write(0xFF);
}
void nexStage(const String& t){ nex("stage.txt=\"" + t + "\""); }
void nexProg (int v)          { nex("progBar.val=" + String(v)); }
void nexTankBar(int i,int p){
  const char* n[5]={"cBar","mBar","yBar","kBar","wBar"};
  nex(String(n[i]) + ".val=" + String(p));
}
void nexPumpPer(int i,int p){
  const char* n[5]={"cPer","mPer","yPer","kPer","wPer"};
  nex(String(n[i]) + ".txt=\"" + String(p) + "\"");
}

// ---------------------------------------------------------------------------
//  Apply a STATUS / STAGE line to the screen (typed test OR real Mega)
// ---------------------------------------------------------------------------
void applyMegaLine(String line){
  line.trim();
  if (line.length()==0) return;

  if (line.startsWith("STAGE:")){
    nexStage(line.substring(6));
    Serial.println("screen stage -> "+line.substring(6));
    return;
  }
  if (line.startsWith("STATUS:")){
    String body=line.substring(7);
    int semi=body.indexOf(';');
    if (semi<0){ Serial.println("STATUS needs ';'"); return; }
    String tanks=body.substring(0,semi), pumps=body.substring(semi+1);
    int ti=0,st=0;
    for (int i=0;i<=(int)tanks.length()&&ti<5;i++)
      if (i==(int)tanks.length()||tanks[i]==','){ nexTankBar(ti++, tanks.substring(st,i).toInt()); delay(8); st=i+1; }
    int pi=0; st=0;
    for (int i=0;i<=(int)pumps.length()&&pi<5;i++)
      if (i==(int)pumps.length()||pumps[i]==','){ nexPumpPer(pi++, pumps.substring(st,i).toInt()); delay(8); st=i+1; }
    Serial.println("screen levels updated: "+line);
    return;
  }
  Serial.println("(ignored) type STATUS:..;.. or STAGE:..");
}

// ---------------------------------------------------------------------------
//  WEB: /recipe
// ---------------------------------------------------------------------------
void handleRecipe(){
  float c=server.arg("C").toFloat(), m=server.arg("M").toFloat(),
        y=server.arg("Y").toFloat(), k=server.arg("K").toFloat(),
        w=server.arg("W").toFloat();

  Serial.printf("Recipe  C:%.1f M:%.1f Y:%.1f K:%.1f W:%.1f  total:%.1f\n",
                c,m,y,k,w,c+m+y+k+w);
  String line="MIX:"+String(c,1)+","+String(m,1)+","+String(y,1)+","+String(k,1)+","+String(w,1);

#if PC_TEST
  Serial.println("[PC_TEST] would send to Mega: "+line);
  nexStage("Dispensing (sim)");
#else
  Serial1.println(line);
  Serial.println("-> Mega: "+line);
  nexStage("Dispensing...");
#endif
  nexProg(0);
  server.send(200,"application/json","{\"ok\":true}");
}
void handleNotFound(){ server.send(404,"text/plain","Not found"); }

// ---------------------------------------------------------------------------
//  Read the mix button from Serial2 (raw bytes 23 01 FF FF FF)
// ---------------------------------------------------------------------------
uint8_t nbuf[8]; int nidx=0;
void readNextionButton(){
  while (Serial2.available()){
    uint8_t b = Serial2.read();
    if (nidx==0 && b!=0x23) continue;
    nbuf[nidx++]=b;
    if (nidx>=5){
      if (nbuf[0]==0x23 && nbuf[2]==0xFF && nbuf[3]==0xFF && nbuf[4]==0xFF)
        onMixButton(nbuf[1]);
      nidx=0;
    }
    if (nidx>=(int)sizeof(nbuf)) nidx=0;
  }
}
void onMixButton(uint8_t id){
  Serial.printf("Nextion button id=%u\n", id);
  if (id==0x01){
    String line="MOTOR:"+String(MIX_SPEED)+","+String(MIX_SECONDS);
#if PC_TEST
    Serial.println("MIX button pressed");
    Serial.println("[PC_TEST] would send to Mega: "+line);
    nexStage("Mixing (sim)");
#else
    Serial1.println(line);
    Serial.println("-> Mega: "+line);
    nexStage("Mixing...");
#endif
  }
}

// ---------------------------------------------------------------------------
//  Serial input
//   PC_TEST : typed lines from USB (you = fake Mega)
//   FINAL   : STATUS/STAGE from Mega on Serial1 + ask LEVELS?
// ---------------------------------------------------------------------------
String inLine="";
#if !PC_TEST
unsigned long lastReq=0;
#endif
void readSerialInput(){
#if PC_TEST
  while (Serial.available()){
    char ch=Serial.read();
    if (ch=='\n'){ applyMegaLine(inLine); inLine=""; }
    else if (ch!='\r'){ inLine+=ch; if(inLine.length()>120) inLine=""; }
  }
#else
  while (Serial1.available()){
    char ch=Serial1.read();
    if (ch=='\n'){ Serial.println("<- Mega: "+inLine); applyMegaLine(inLine); inLine=""; }
    else if (ch!='\r'){ inLine+=ch; if(inLine.length()>120) inLine=""; }
  }
  if (millis()-lastReq>3000){ lastReq=millis(); Serial1.println("LEVELS?"); }
#endif
}

// ---------------------------------------------------------------------------
void setup(){
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);          // Nextion
#if !PC_TEST
  Serial1.begin(9600, SERIAL_8N1, MEGA_RX, MEGA_TX); // Mega
#endif
  delay(1500);

  if (!LittleFS.begin(true)) Serial.println("LittleFS mount FAILED - upload data folder");
  else {
    Serial.println("LittleFS mounted");
    if(!LittleFS.exists("/index.html")) Serial.println("WARN: /index.html missing");
    if(!LittleFS.exists("/mixbox.js"))  Serial.println("WARN: /mixbox.js missing");
  }

  WiFi.mode(WIFI_AP);
  bool ok=WiFi.softAP(AP_SSID,AP_PASS);
  Serial.printf("softAP \"%s\" %s\n",AP_SSID, ok?"started":"FAILED");
  Serial.print("Open http://"); Serial.println(WiFi.softAPIP());

  server.on("/recipe",handleRecipe);
  server.serveStatic("/",LittleFS,"/index.html");
  server.serveStatic("/index.html",LittleFS,"/index.html");
  server.serveStatic("/mixbox.js",LittleFS,"/mixbox.js");
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("Web server running.");

  nexStage("Ready");
  nexProg(0);

#if PC_TEST
  Serial.println(">>> PC_TEST MODE (you are the fake Mega)");
  Serial.println("    Type:  STATUS:80,60,90,40,99;95,70,50,85,30");
  Serial.println("    Type:  STAGE:Dispensing Cyan");
  Serial.println("    Press the screen MIX button -> prints MOTOR line.");
#else
  Serial.println(">>> FINAL MODE (talking to Mega)");
#endif
}

void loop(){
  server.handleClient();
  readNextionButton();   // mix button (raw bytes)
  readSerialInput();     // PC_TEST: typed lines | FINAL: Mega lines
}
