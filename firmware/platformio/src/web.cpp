#include "web.h"

#include <WebServer.h>
#include <WiFi.h>

#include "app.h"
#include "config.h"
#include "web_page.h"

namespace {

WebServer server(80);

// A number given as ?name=..., rejecting empty or partly numeric text.
bool numberArg(const char* name, float& out) {
  if (!server.hasArg(name)) return false;
  String v = server.arg(name);
  char* end = nullptr;
  out = strtof(v.c_str(), &end);
  return v.length() > 0 && end && *end == 0;
}

void handleState() {
  uint32_t since = server.hasArg("since") ? strtoul(server.arg("since").c_str(), nullptr, 10) : 0;
  String out;
  appStateJson(out, since);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", out);
}

void handleCommand() {
  String c = server.arg("c");
  if (c != "enable" && c != "disable" && c != "grip" && c != "ungrip" && c != "demo") {
    server.send(400, "text/plain", "Unknown command");
    return;
  }
  const char* reply = appCommand(c.c_str());
  Serial.printf("[web] %s: %s\n", c.c_str(), reply);
  server.send(200, "text/plain", reply);
}

void handleServo() {
  float minUs, maxUs, tripA;
  if (!numberArg("min", minUs) || !numberArg("max", maxUs) || !numberArg("trip", tripA)) {
    server.send(400, "text/plain", "Send min, max and trip as numbers");
    return;
  }
  const char* reply = appSetServo((int)lroundf(minUs), (int)lroundf(maxUs), tripA);
  Serial.printf("[web] %s\n", reply);
  server.send(200, "text/plain", reply);
}

}  // namespace

void webBegin() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_SSID, nullptr, WIFI_CHANNEL);  // no password
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/cmd", HTTP_POST, handleCommand);
  server.on("/api/servo", HTTP_POST, handleServo);
  server.onNotFound([] {
    server.sendHeader("Location", "/");
    server.send(302, "text/plain", "");
  });
  server.begin();
}

void webPoll() { server.handleClient(); }

int webClients() { return WiFi.softAPgetStationNum(); }
