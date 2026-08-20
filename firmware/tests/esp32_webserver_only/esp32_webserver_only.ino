/* ===========================================================================
   BRING-UP TEST — superseded by firmware/esp32_controller
   ---------------------------------------------------------------------------
   The smallest sketch that proves the phone -> WiFi -> ESP32 link works, with
   no Mega and no Nextion attached. Hosts the AP, serves the web app from
   LittleFS, and prints any received recipe to the USB Serial Monitor.

   Chain being tested:   phone/app  --WiFi-->  ESP32  -->  USB Serial Monitor

   Kept because it is the right first step when bringing up a fresh ESP32 or
   debugging LittleFS: if the recipe prints here, the whole web half is good
   and any remaining fault is downstream in the UART or the Mega.

   NOTE: this sketch needs its own copy of the web app in a data/ folder next
   to it. Copy firmware/esp32_controller/data/ here before uploading LittleFS.

   Board: "ESP32 Dev Module".  Uses WiFi.h, WebServer.h, LittleFS.h (ESP32 core).
=========================================================================== */

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>

const char* AP_SSID = "PaintMixer";
const char* AP_PASS = "mixmixer";     // >= 8 chars, or "" for an open network

WebServer server(80);

// GET /recipe?C=..&M=..&Y=..&K=..&W=..  ->  print to Serial, reply OK
void handleRecipe() {
  float c = server.arg("C").toFloat();
  float m = server.arg("M").toFloat();
  float y = server.arg("Y").toFloat();
  float k = server.arg("K").toFloat();
  float w = server.arg("W").toFloat();

  Serial.println("---- Recipe received ----");
  Serial.printf("  C: %.1f ml\n", c);
  Serial.printf("  M: %.1f ml\n", m);
  Serial.printf("  Y: %.1f ml\n", y);
  Serial.printf("  K: %.1f ml\n", k);
  Serial.printf("  W: %.1f ml\n", w);
  Serial.printf("  total: %.1f ml\n", c + m + y + k + w);

  server.send(200, "application/json", "{\"ok\":true}");
}

void handleNotFound() { server.send(404, "text/plain", "Not found"); }

void setup() {
  Serial.begin(115200);
  delay(300);

  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount FAILED — did you upload the data folder?");
  } else {
    Serial.println("LittleFS mounted.");
    if (!LittleFS.exists("/index.html")) Serial.println("WARNING: /index.html missing.");
    if (!LittleFS.exists("/mixbox.js"))  Serial.println("WARNING: /mixbox.js missing.");
  }

  WiFi.mode(WIFI_AP);
  bool ok = WiFi.softAP(AP_SSID, AP_PASS);
  Serial.printf("softAP \"%s\" %s\n", AP_SSID, ok ? "started" : "FAILED");
  Serial.print("Connect a phone, then open http://");
  Serial.println(WiFi.softAPIP());       // 192.168.4.1

  server.on("/recipe", handleRecipe);
  server.serveStatic("/", LittleFS, "/index.html");
  server.serveStatic("/index.html", LittleFS, "/index.html");
  server.serveStatic("/mixbox.js", LittleFS, "/mixbox.js");
  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("Web server running.");
}

void loop() {
  server.handleClient();
}
