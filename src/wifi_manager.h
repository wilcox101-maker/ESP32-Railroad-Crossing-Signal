#pragma once
// Wi-Fi manager, modelled on WLED's connection handling (wled00/wled.cpp: handleConnection(),
// initAP(); wled00/const.h: AP_BEHAVIOR_NO_CONN):
// - join the saved home network;
// - open the crossing's own access point whenever it is not on that network: straight away if
//   no network is saved, otherwise once 12 s pass without a connection (at boot, or after the
//   connection is lost), with a captive portal so phones pop the page up by themselves;
// - close the access point once connected (here 30 s later if a phone is on it, so the page can
//   show the new address first);
// - retry the home network every 18 s, or every 5 min while a phone is on the access point,
//   because searching changes the radio channel and would knock that phone off (WLED does the same).
// The home network's name and password are kept in the board's own flash (NVS "wifi"), never in
// the repository; a settings reset leaves them alone. Included once, from main.cpp.
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <esp_wifi.h>

namespace wifimgr {
static DNSServer dns;
static String ssid, pass;            // saved home network ("" = none)
static bool apOn = false, linkUp = false;
static uint32_t lastAttempt = 0, apOffAt = 0;
static int apClientsSeen = 0;
static const IPAddress AP_IP(192, 168, 4, 1);

static void load() {
  Preferences p;
  p.begin("wifi", false);                      // read-write, so a first boot creates it quietly
  ssid = p.getString("ssid", STA_SSID);        // first boot: the build's optional default
  pass = p.getString("pass", STA_PASSWORD);
  p.end();
}

static void save(const String &s, const String &pw) {
  Preferences p;
  p.begin("wifi", false);
  p.putString("ssid", s);
  p.putString("pass", pw);
  p.end();
  ssid = s; pass = pw;
}

static int apClients() {
  wifi_sta_list_t l;
  return apOn && esp_wifi_ap_get_sta_list(&l) == ESP_OK ? l.num : 0;
}

static void apStart() {
  if (apOn) return;
  WiFi.mode(WIFI_AP_STA);                       // STA stays up so networks can be scanned
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  if (!WiFi.softAP(AP_SSID, AP_PASSWORD)) { Serial.println("[wifi] ERROR: access point did not start"); return; }
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", AP_IP);                    // captive portal: every name points here
  apOn = true; apOffAt = 0;
  Serial.printf("[wifi] AP %s  http://%s/\n", AP_SSID, AP_IP.toString().c_str());
}

static void apStop() {
  if (!apOn) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apOn = false; apOffAt = 0;
  Serial.println("[wifi] AP off: on the home network");
}

static void connect() {
  lastAttempt = millis() | 1;
  if (!ssid.length()) return;
  WiFi.mode(apOn ? WIFI_AP_STA : WIFI_STA);
  WiFi.disconnect(false);
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
  Serial.printf("[wifi] joining %s\n", ssid.c_str());
}

static void mdnsStart() {
  MDNS.end();
  if (MDNS.begin(MDNS_NAME)) MDNS.addService("http", "tcp", 80);
}

static void setup() {
  WiFi.persistent(false);                       // we keep the credentials ourselves
  WiFi.setAutoReconnect(false);                 // and do the reconnecting, like WLED
  WiFi.setHostname(MDNS_NAME);
  load();
  if (ssid.length()) connect(); else apStart();
  mdnsStart();
}

// Called from loop().
static void loop(uint32_t now) {
  if (apOn) dns.processNextRequest();
  static uint32_t lastCheck = 0;                // the rest only needs a look four times a second
  if (now - lastCheck < 250) return;
  lastCheck = now;
  const bool up = WiFi.status() == WL_CONNECTED;
  if (up) {
    if (!linkUp) {                              // newly connected
      linkUp = true;
      Serial.printf("[wifi] on %s  http://%s/  http://%s.local/\n", ssid.c_str(),
                    WiFi.localIP().toString().c_str(), MDNS_NAME);
      mdnsStart();
      if (apOn) apOffAt = (now + (apClients() ? 30000UL : 0UL)) | 1;
    }
    if (apOffAt && (int32_t)(now - apOffAt) >= 0) apStop();
    return;
  }
  if (linkUp) { linkUp = false; lastAttempt = now | 1; Serial.println("[wifi] lost the home network"); }
  apOffAt = 0;
  const int clients = apClients();
  if (clients != apClientsSeen) {               // a phone joined or left the access point
    apClientsSeen = clients;
    if (clients && ssid.length()) WiFi.disconnect(false);   // stop searching so the AP works
  }
  if (ssid.length() && now - lastAttempt > (clients ? 300000UL : 18000UL)) connect();
  if (!apOn && now - lastAttempt > 12000UL) apStart();
}

static bool connected() { return linkUp; }

// Strings for the web server's JSON
static String jsonEsc(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    const char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += c;
  }
  return o;
}

// One buffer on the stack, no heap: the page asks for this every few seconds.
static void statusJson(char *out, size_t n) {
  const String s = jsonEsc(ssid);
  snprintf(out, n, "{\"ssid\":\"%s\",\"connected\":%s,\"ip\":\"%s\",\"rssi\":%d,\"host\":\"" MDNS_NAME ".local\","
           "\"ap\":%s,\"apssid\":\"" AP_SSID "\",\"apip\":\"192.168.4.1\"}",
           s.c_str(), linkUp ? "true" : "false", linkUp ? WiFi.localIP().toString().c_str() : "",
           linkUp ? (int)WiFi.RSSI() : 0, apOn ? "true" : "false");
}
// Starts a scan the first time, then returns {"scanning":true} until it is done.
static String scanJson() {
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) { WiFi.scanNetworks(true); return "{\"scanning\":true}"; }
  if (n == WIFI_SCAN_RUNNING) return "{\"scanning\":true}";
  String j;
  j.reserve(1200);                              // one allocation for the whole list
  j = "{\"nets\":[";
  int shown = 0;
  for (int i = 0; i < n && shown < 20; i++) {
    const String s = WiFi.SSID(i);
    if (!s.length()) continue;                  // hidden network
    bool dup = false;                           // one entry per name, the strongest comes first
    for (int k = 0; k < i && !dup; k++) dup = WiFi.SSID(k) == s && WiFi.RSSI(k) >= WiFi.RSSI(i);
    if (dup) continue;
    j += shown++ ? "," : "";
    j += "{\"ssid\":\"" + jsonEsc(s) + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
         ",\"lock\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true") + "}";
  }
  WiFi.scanDelete();
  return j + "]}";
}

// The name must be 1-32 bytes; the password empty (open network) or 8-63 characters (WPA2).
static bool valid(const String &s, const String &pw) {
  return s.length() >= 1 && s.length() <= 32 && (pw.length() == 0 || (pw.length() >= 8 && pw.length() <= 63));
}

static void join(const String &s, const String &pw) { save(s, pw); linkUp = false; connect(); }

static void forget() {
  save("", "");
  linkUp = false;
  WiFi.disconnect(false);
  apStart();
}
}  // namespace wifimgr
