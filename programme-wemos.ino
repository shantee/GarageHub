#include <ESP8266WiFi.h>
#include <ESP8266WiFiMulti.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>

#define RELAY_PIN D6   // D6 = GPIO12

ESP8266WiFiMulti wifiMulti;
ESP8266WebServer server(80);

// --------------------------------------------------
// INFOS A REMPLACER AVANT UPLOAD SUR LE WEMOS
// NE PAS METTRE LES VRAIS MOTS DE PASSE SUR GITHUB
// --------------------------------------------------

// Wi-Fi maison / repeteur
const char* WIFI1_SSID = "XXXXXXXX";
const char* WIFI1_PASS = "XXXXXXXX";

const char* WIFI2_SSID = "XXXXXXXX";
const char* WIFI2_PASS = "XXXXXXXX";

// Wi-Fi de secours cree par le Wemos
// AP_PASS doit faire au moins 8 caracteres
const char* AP_SSID = "GARAGE";
const char* AP_PASS = "XXXXXXXX";

// OTA
const char* OTA_HOSTNAME = "Garage";
const char* OTA_PASSWORD = "XXXXXXXX";

// Timings
const unsigned long WIFI_CHECK_INTERVAL = 15000;                    // 15 sec
const unsigned long WIFI_MAX_LOST_TIME = 10UL * 60UL * 1000UL;      // 10 min
const unsigned long AUTO_REBOOT_AFTER = 3UL * 60UL * 60UL * 1000UL; // 3 h
const unsigned long MIN_PULSE_INTERVAL = 2500;                      // anti double clic

unsigned long bootMillis = 0;
unsigned long lastWifiCheck = 0;
unsigned long lastStaOk = 0;
unsigned long lastPulse = 0;
unsigned long pulseCount = 0;

bool otaRunning = false;
String lastAction = "Demarrage";

// --------------------------------------------------
// RELAIS LOW LEVEL TRIGGER
// ON  = on tire IN vers GND
// OFF = on relache la ligne en INPUT
// --------------------------------------------------

void relayOn() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
}

void relayOff() {
  pinMode(RELAY_PIN, INPUT);
}

bool pulseRelay(unsigned long durationMs) {
  unsigned long now = millis();

  if (lastPulse > 0 && now - lastPulse < MIN_PULSE_INTERVAL) {
    lastAction = "Impulsion refusee : trop rapide";
    return false;
  }

  lastPulse = now;
  pulseCount++;

  relayOn();
  delay(durationMs);
  relayOff();

  lastAction = "Impulsion " + String(durationMs) + " ms";
  return true;
}

// --------------------------------------------------
// CORS POUR APPLICATION ANDROID / CAPACITOR
// --------------------------------------------------

void addCorsHeaders() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Access-Control-Allow-Private-Network", "true");
}

void sendText(int code, const String& text) {
  addCorsHeaders();
  server.send(code, "text/plain", text);
}

void sendHtml(int code, const String& html) {
  addCorsHeaders();
  server.send(code, "text/html", html);
}

void sendJson(int code, const String& json) {
  addCorsHeaders();
  server.send(code, "application/json", json);
}

void handleOptions() {
  addCorsHeaders();
  server.send(204, "text/plain", "");
}

// --------------------------------------------------
// UTILS
// --------------------------------------------------

String uptimeText() {
  unsigned long seconds = millis() / 1000;
  unsigned long minutes = seconds / 60;
  unsigned long hours = minutes / 60;
  unsigned long days = hours / 24;

  seconds %= 60;
  minutes %= 60;
  hours %= 24;

  String s = "";
  if (days > 0) s += String(days) + "j ";
  s += String(hours) + "h ";
  s += String(minutes) + "m ";
  s += String(seconds) + "s";
  return s;
}

String wifiStatusText() {
  wl_status_t st = WiFi.status();

  if (st == WL_CONNECTED) return "Connecte";
  if (st == WL_NO_SSID_AVAIL) return "SSID introuvable";
  if (st == WL_CONNECT_FAILED) return "Echec connexion";
  if (st == WL_IDLE_STATUS) return "Idle";
  if (st == WL_DISCONNECTED) return "Deconnecte";

  return "Statut inconnu";
}

String wifiQualityText(int rssi) {
  if (rssi >= -60) return "Excellent";
  if (rssi >= -70) return "Bon";
  if (rssi >= -80) return "Moyen";
  if (rssi >= -87) return "Faible";
  return "Tres mauvais";
}

String ipOrNone(IPAddress ip) {
  if (ip[0] == 0 && ip[1] == 0 && ip[2] == 0 && ip[3] == 0) {
    return "aucune";
  }
  return ip.toString();
}

// --------------------------------------------------
// PAGE WEB MINIMALE DU WEMOS
// --------------------------------------------------

String rootPage() {
  String html = "";
  html += "<!doctype html><html><head>";
  html += "<meta charset='utf-8'>";
  html += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
  html += "<title>Garage</title>";
  html += "<style>";
  html += "body{font-family:Arial;background:#101018;color:white;text-align:center;padding:28px}";
  html += "h1{font-size:42px;margin:10px 0 20px}";
  html += "a{display:block;margin:14px auto;padding:18px;max-width:320px;border-radius:16px;";
  html += "background:#ffd84d;color:#111;text-decoration:none;font-weight:bold;font-size:22px}";
  html += ".long{background:#69e6ff}";
  html += ".info{background:#b9ff8a}";
  html += ".danger{background:#ff7676}";
  html += "p{opacity:.75}";
  html += "</style></head><body>";
  html += "<h1>Garage</h1>";
  html += "<p>Wemos D1 - API legere</p>";
  html += "<a href='/open'>OUVRIR / IMPULSION</a>";
  html += "<a class='long' href='/long'>APPUI LONG</a>";
  html += "<a class='info' href='/info'>INFOS</a>";
  html += "<a class='danger' href='/reboot'>REBOOT</a>";
  html += "<p>Secours : Wi-Fi GARAGE puis http://192.168.4.1</p>";
  html += "</body></html>";

  return html;
}

// --------------------------------------------------
// INFOS TEXTE
// --------------------------------------------------

String infoText() {
  int rssi = WiFi.RSSI();

  String s = "";
  s += "GARAGE - Wemos D1 / ESP8266\n";
  s += "--------------------------------\n";
  s += "Etat: OK\n";
  s += "Derniere action: " + lastAction + "\n";
  s += "Nombre impulsions: " + String(pulseCount) + "\n";
  s += "Uptime: " + uptimeText() + "\n";
  s += "Reboot auto: toutes les 3h\n";
  s += "\n";

  s += "Wi-Fi normal / STA\n";
  s += "--------------------------------\n";
  s += "Statut: " + wifiStatusText() + "\n";
  s += "SSID connecte: " + WiFi.SSID() + "\n";
  s += "IP STA: " + ipOrNone(WiFi.localIP()) + "\n";
  s += "Gateway: " + ipOrNone(WiFi.gatewayIP()) + "\n";
  s += "RSSI: " + String(rssi) + " dBm (" + wifiQualityText(rssi) + ")\n";
  s += "MAC STA: " + WiFi.macAddress() + "\n";
  s += "\n";

  s += "Wi-Fi secours / AP\n";
  s += "--------------------------------\n";
  s += "SSID secours: " + String(AP_SSID) + "\n";
  s += "IP secours: " + WiFi.softAPIP().toString() + "\n";
  s += "Clients connectes au secours: " + String(WiFi.softAPgetStationNum()) + "\n";
  s += "MAC AP: " + WiFi.softAPmacAddress() + "\n";
  s += "\n";

  s += "Reseaux connus\n";
  s += "--------------------------------\n";
  s += "1: " + String(WIFI1_SSID) + "\n";
  s += "2: " + String(WIFI2_SSID) + "\n";
  s += "\n";

  s += "Systeme\n";
  s += "--------------------------------\n";
  s += "Chip ID: " + String(ESP.getChipId()) + "\n";
  s += "CPU: " + String(ESP.getCpuFreqMHz()) + " MHz\n";
  s += "Free heap: " + String(ESP.getFreeHeap()) + " bytes\n";
  s += "Heap fragmentation: " + String(ESP.getHeapFragmentation()) + " %\n";
  s += "Flash size: " + String(ESP.getFlashChipSize()) + " bytes\n";
  s += "Sketch size: " + String(ESP.getSketchSize()) + " bytes\n";
  s += "Free sketch space: " + String(ESP.getFreeSketchSpace()) + " bytes\n";
  s += "Reset reason: " + ESP.getResetReason() + "\n";
  s += "SDK: " + String(ESP.getSdkVersion()) + "\n";
  s += "\n";

  s += "Endpoints utiles\n";
  s += "--------------------------------\n";
  s += "/\n";
  s += "/ping\n";
  s += "/open\n";
  s += "/pulse\n";
  s += "/long\n";
  s += "/info\n";
  s += "/status\n";
  s += "/scan\n";
  s += "/wifi\n";
  s += "/reboot\n";

  return s;
}

// --------------------------------------------------
// HANDLERS HTTP
// --------------------------------------------------

void handleRoot() {
  sendHtml(200, rootPage());
}

void handleOpen() {
  bool ok = pulseRelay(700);

  if (ok) {
    sendText(200, "OK: impulsion garage envoyee");
  } else {
    sendText(429, "Trop rapide: attends 2 ou 3 secondes");
  }
}

void handleLong() {
  bool ok = pulseRelay(2000);

  if (ok) {
    sendText(200, "OK: appui long envoye");
  } else {
    sendText(429, "Trop rapide: attends 2 ou 3 secondes");
  }
}

void handlePing() {
  sendText(200, "OK");
}

void handleInfo() {
  sendText(200, infoText());
}

void handleStatusJson() {
  String json = "{";
  json += "\"ok\":true,";
  json += "\"lastAction\":\"" + lastAction + "\",";
  json += "\"pulseCount\":" + String(pulseCount) + ",";
  json += "\"uptime\":\"" + uptimeText() + "\",";
  json += "\"staStatus\":\"" + wifiStatusText() + "\",";
  json += "\"staSsid\":\"" + WiFi.SSID() + "\",";
  json += "\"staIp\":\"" + ipOrNone(WiFi.localIP()) + "\",";
  json += "\"apSsid\":\"" + String(AP_SSID) + "\",";
  json += "\"apIp\":\"" + WiFi.softAPIP().toString() + "\",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  json += "\"freeHeap\":" + String(ESP.getFreeHeap()) + ",";
  json += "\"heapFragmentation\":" + String(ESP.getHeapFragmentation());
  json += "}";

  sendJson(200, json);
}

void handleScan() {
  String s = "";
  s += "Scan Wi-Fi...\n\n";

  int n = WiFi.scanNetworks(false, true);

  if (n <= 0) {
    s += "Aucun reseau trouve.\n";
  } else {
    for (int i = 0; i < n; i++) {
      s += String(i + 1) + ". ";
      s += WiFi.SSID(i);
      s += " | ";
      s += String(WiFi.RSSI(i));
      s += " dBm";
      s += " | canal ";
      s += String(WiFi.channel(i));

      if (WiFi.SSID(i) == WIFI1_SSID || WiFi.SSID(i) == WIFI2_SSID) {
        s += "  <-- connu";
      }

      s += "\n";
      yield();
    }
  }

  WiFi.scanDelete();
  sendText(200, s);
}

void handleWifiReconnect() {
  relayOff();
  lastAction = "Reconnexion Wi-Fi demandee";

  sendText(200, "Reconnexion Wi-Fi lancee. Recharge /info dans quelques secondes.");

  delay(300);
  WiFi.disconnect(false);
  delay(500);
  wifiMulti.run();
}

void handleReboot() {
  relayOff();
  sendText(200, "Redemarrage...");
  delay(500);
  ESP.restart();
}

void handleNotFound() {
  sendText(404, "Not found");
}

// --------------------------------------------------
// WI-FI / OTA / SERVER
// --------------------------------------------------

void setupWifi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.setAutoReconnect(true);
  WiFi.hostname(OTA_HOSTNAME);

  wifiMulti.addAP(WIFI1_SSID, WIFI1_PASS);
  wifiMulti.addAP(WIFI2_SSID, WIFI2_PASS);

  IPAddress apIP(192, 168, 4, 1);
  IPAddress apGateway(192, 168, 4, 1);
  IPAddress apSubnet(255, 255, 255, 0);

  WiFi.softAPConfig(apIP, apGateway, apSubnet);
  WiFi.softAP(AP_SSID, AP_PASS);

  Serial.println();
  Serial.println("Wi-Fi secours actif:");
  Serial.print("SSID AP: ");
  Serial.println(AP_SSID);
  Serial.print("IP AP: ");
  Serial.println(WiFi.softAPIP());

  Serial.println("Connexion Wi-Fi maison / repeteur...");

  unsigned long start = millis();

  while (millis() - start < 20000) {
    if (wifiMulti.run() == WL_CONNECTED) {
      lastStaOk = millis();

      Serial.println();
      Serial.println("Wi-Fi STA connecte:");
      Serial.print("SSID: ");
      Serial.println(WiFi.SSID());
      Serial.print("IP: ");
      Serial.println(WiFi.localIP());
      Serial.print("RSSI: ");
      Serial.println(WiFi.RSSI());
      return;
    }

    Serial.print(".");
    delay(500);
    yield();
  }

  Serial.println();
  Serial.println("Pas de Wi-Fi maison. Mode secours uniquement.");
}

void setupOTA() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA.onStart([]() {
    otaRunning = true;
    relayOff();
    Serial.println("OTA start");
  });

  ArduinoOTA.onEnd([]() {
    relayOff();
    otaRunning = false;
    Serial.println("\nOTA end");
  });

  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("OTA: %u%%\r", (progress / (total / 100)));
    yield();
  });

  ArduinoOTA.onError([](ota_error_t error) {
    relayOff();
    otaRunning = false;
    Serial.printf("OTA error [%u]\n", error);
  });

  ArduinoOTA.begin();
  Serial.println("OTA actif.");
}

void setupServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/", HTTP_OPTIONS, handleOptions);

  server.on("/open", HTTP_GET, handleOpen);
  server.on("/open", HTTP_OPTIONS, handleOptions);

  server.on("/pulse", HTTP_GET, handleOpen);
  server.on("/pulse", HTTP_OPTIONS, handleOptions);

  server.on("/long", HTTP_GET, handleLong);
  server.on("/long", HTTP_OPTIONS, handleOptions);

  server.on("/ping", HTTP_GET, handlePing);
  server.on("/ping", HTTP_OPTIONS, handleOptions);

  server.on("/info", HTTP_GET, handleInfo);
  server.on("/info", HTTP_OPTIONS, handleOptions);

  server.on("/status", HTTP_GET, handleStatusJson);
  server.on("/status", HTTP_OPTIONS, handleOptions);

  server.on("/api/status", HTTP_GET, handleStatusJson);
  server.on("/api/status", HTTP_OPTIONS, handleOptions);

  server.on("/scan", HTTP_GET, handleScan);
  server.on("/scan", HTTP_OPTIONS, handleOptions);

  server.on("/wifi", HTTP_GET, handleWifiReconnect);
  server.on("/wifi", HTTP_OPTIONS, handleOptions);

  server.on("/reboot", HTTP_GET, handleReboot);
  server.on("/reboot", HTTP_OPTIONS, handleOptions);

  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("Serveur web actif.");
}

// --------------------------------------------------
// SETUP / LOOP
// --------------------------------------------------

void setup() {
  bootMillis = millis();

  relayOff();

  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("Demarrage Garage...");

  setupWifi();
  setupOTA();
  setupServer();

  lastAction = "Demarrage OK";
  Serial.println("Pret.");
}

void loop() {
  ArduinoOTA.handle();
  server.handleClient();

  if (millis() - lastWifiCheck > WIFI_CHECK_INTERVAL) {
    lastWifiCheck = millis();

    if (WiFi.status() == WL_CONNECTED) {
      lastStaOk = millis();
    } else {
      relayOff();
      wifiMulti.run();
    }
  }

  if (!otaRunning && lastStaOk > 0 && millis() - lastStaOk > WIFI_MAX_LOST_TIME) {
    relayOff();
    delay(300);
    ESP.restart();
  }

  if (!otaRunning && millis() - bootMillis > AUTO_REBOOT_AFTER) {
    relayOff();
    delay(300);
    ESP.restart();
  }

  yield();
}
