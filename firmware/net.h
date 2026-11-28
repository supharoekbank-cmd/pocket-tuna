// Pocket Tuna network task: Wi-Fi, setup hotspot (captive portal), NTP, account sync with Supabase.
// Runs on core 0; publishes a NetView snapshot that the UI copies each frame.
#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <ArduinoJson.h>

#define SB_URL "https://ltqbquaazmspeludhabx.supabase.co"
#define SB_KEY "sb_publishable_plLi9gVBXrKLe-8TUZY-gw_8Dt-Nh-B"

static NetView NVs;                 // staging copy owned by the net task
static SemaphoreHandle_t nvMux;
static volatile uint32_t ntpLocal = 0;   // set when NTP gives a time (local seconds)
struct NetCmd { int cmd; char arg[24]; };
static QueueHandle_t netQ;
static Preferences np;
static String wSsid, wPass, aUser, aTok;
static WebServer *web = nullptr;
static DNSServer *dns = nullptr;
static String scanOpts;
static String pendSsid, pendPass, pendUser, pendPin; static bool pendSave = false;
static uint32_t portalStopAt = 0;
static JsonDocument appsDoc; static bool haveDoc = false;
struct PendOp { int cmd; char arg[24]; };
static PendOp ops[16]; static int nOps = 0;
static uint32_t lastSync = 0; static bool syncReq = true;
static String *petIn = nullptr, *petOut = nullptr;   // pet save exchange with the UI thread
static volatile bool loginChanged = false;

void pt_netCmd(int cmd, const char *arg) {
  if (!netQ) return;
  NetCmd c; c.cmd = cmd; c.arg[0] = 0; if (arg) strncpy(c.arg, arg, sizeof(c.arg) - 1);
  xQueueSend(netQ, &c, 0);
}
static void publish() { xSemaphoreTake(nvMux, portMAX_DELAY); NVs.ver++; xSemaphoreGive(nvMux); }
// called from the UI loop
static void netPull() {
  if (!nvMux) return;
  xSemaphoreTake(nvMux, portMAX_DELAY);
  if (NVs.ver != NV.ver) memcpy(&NV, &NVs, sizeof(NV));
  xSemaphoreGive(nvMux);
}
static void setMsg(const char *m) { xSemaphoreTake(nvMux, portMAX_DELAY); strncpy(NVs.portalMsg, m, sizeof(NVs.portalMsg) - 1); NVs.ver++; xSemaphoreGive(nvMux); }

static void localDate(char *o, int addDays = 0) {
  time_t t = time(nullptr) + 7 * 3600 + addDays * 86400; struct tm g; gmtime_r(&t, &g);
  sprintf(o, "%04d-%02d-%02d", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday);
}

static int rpc(const char *fn, const String &body, String &out) {
  NetworkClientSecure cli; cli.setInsecure();
  HTTPClient http; http.setTimeout(12000);
  if (!http.begin(cli, String(SB_URL) + "/rest/v1/rpc/" + fn)) return -1;
  http.addHeader("apikey", SB_KEY); http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  if (code > 0) out = http.getString();
  http.end();
  return code;
}
static String jstr(const String &s) { JsonDocument d; d.set(s); String o; serializeJson(d, o); return o; }

// ---- build the UI view from the apps JSON
static void buildView() {
  xSemaphoreTake(nvMux, portMAX_DELAY);
  NVs.ntodo = 0; NVs.nev = 0;
  JsonArray td = appsDoc["todo"].as<JsonArray>();
  for (JsonObject t : td) {
    if (NVs.ntodo >= 24) break;
    NetTodo &o = NVs.todo[NVs.ntodo++];
    strlcpy(o.id, t["id"] | "", sizeof o.id); strlcpy(o.t, t["t"] | "", sizeof o.t);
    strlcpy(o.tm, t["tm"] | "", sizeof o.tm); strlcpy(o.due, t["due"] | "", sizeof o.due); o.done = t["done"] | false;
  }
  char today[12]; localDate(today);
  JsonArray ev = appsDoc["ev"].as<JsonArray>();
  for (JsonObject e : ev) {
    const char *d = e["d"] | "";
    if (strcmp(d, today) < 0) continue;
    if (NVs.nev >= 24) break;
    NetEv &o = NVs.ev[NVs.nev++];
    strlcpy(o.id, e["id"] | "", sizeof o.id); strlcpy(o.t, e["t"] | "", sizeof o.t); strlcpy(o.d, d, sizeof o.d); strlcpy(o.tm, e["tm"] | "", sizeof o.tm);
  }
  // sort events by date+time
  for (int i = 1; i < NVs.nev; i++) for (int j = i; j > 0; j--) {
    NetEv &a = NVs.ev[j - 1], &b = NVs.ev[j];
    int c = strcmp(a.d, b.d); if (c == 0) c = strcmp(a.tm[0] ? a.tm : "00:00", b.tm[0] ? b.tm : "00:00");
    if (c > 0) { NetEv t = a; a = b; b = t; } else break;
  }
  JsonObject w = appsDoc["water"];
  NVs.waterCup = w["cup"] | 250; NVs.waterGoal = w["goal"] | 2000; NVs.waterToday = w["log"][today] | 0;
  NVs.ver++;
  xSemaphoreGive(nvMux);
}
static bool applyOps() {
  if (!nOps) return false;
  char today[12]; localDate(today);
  for (int i = 0; i < nOps; i++) {
    if (ops[i].cmd == NC_TODO) {
      for (JsonObject t : appsDoc["todo"].as<JsonArray>()) if (!strcmp(t["id"] | "", ops[i].arg)) {
        bool d = !(t["done"] | false); t["done"] = d;
        if (d) t["doneAt"] = (uint64_t)time(nullptr) * 1000ULL; else t.remove("doneAt");
      }
    } else if (ops[i].cmd == NC_WATER) {
      if (!appsDoc["water"].is<JsonObject>()) { appsDoc["water"]["cup"] = 250; appsDoc["water"]["goal"] = 2000; }
      int cup = appsDoc["water"]["cup"] | 250, v = appsDoc["water"]["log"][today] | 0;
      v += atoi(ops[i].arg) * cup; if (v < 0) v = 0;
      appsDoc["water"]["log"][today] = v;
    }
  }
  nOps = 0;
  appsDoc["ts"] = (uint64_t)time(nullptr) * 1000ULL;
  return true;
}
static bool doSync() {
  if (!aTok.length() || WiFi.status() != WL_CONNECTED) return false;
  NVs.syncing = 1; publish();
  String out, body = "{\"p_user\":" + jstr(aUser) + ",\"p_token\":" + jstr(aTok) + "}";
  int code = rpc("tama_apps_get", body, out);
  bool ok = false;
  if (code == 200) {
    JsonDocument r;
    if (!deserializeJson(r, out) && (r["ok"] | false)) {
      if (r["apps"].is<JsonObject>()) appsDoc.set(r["apps"]); else appsDoc.to<JsonObject>();
      haveDoc = true; ok = true;
      if (applyOps()) {
        String sb = "{\"p_user\":" + jstr(aUser) + ",\"p_token\":" + jstr(aTok) + ",\"p_apps\":"; serializeJson(appsDoc, sb); sb += "}";
        String o2; rpc("tama_apps_save", sb, o2);
      }
      buildView();
      String po; if (rpc("tama_load", body, po) == 200) { xSemaphoreTake(nvMux, portMAX_DELAY); delete petIn; petIn = new String(po); xSemaphoreGive(nvMux); }
      xSemaphoreTake(nvMux, portMAX_DELAY); NVs.acct = 1; NVs.syncAt = time(nullptr); NVs.ver++; xSemaphoreGive(nvMux);
    } else if (!strcmp(r["err"] | "", "auth")) { xSemaphoreTake(nvMux, portMAX_DELAY); NVs.acct = 2; NVs.ver++; xSemaphoreGive(nvMux); }
  }
  NVs.syncing = 0; publish();
  return ok;
}
static String loginRpc(const String &user, const String &pin, String &tokOut, String &userOut) {
  String out, body = "{\"p_user\":" + jstr(user) + ",\"p_pin\":" + jstr(pin) + "}";
  int code = rpc("tama_login", body, out);
  if (code != 200) return "ต่อเซิร์ฟเวอร์ไม่ได้ (" + String(code) + ")";
  JsonDocument r; if (deserializeJson(r, out)) return "ข้อมูลผิดพลาด";
  if (r["ok"] | false) { tokOut = (const char *)(r["token"] | ""); userOut = (const char *)(r["user"] | ""); return ""; }
  String e = r["err"] | "";
  if (e == "locked") return "ใส่ผิดหลายครั้ง รอ " + String((int)(r["wait"] | 15)) + " นาที";
  return "ชื่อผู้ใช้หรือ PIN ไม่ถูกต้อง";
}

// ---- setup hotspot
static const char PAGE_HEAD[] PROGMEM = R"(<!doctype html><html lang=th><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>Pocket Tuna</title>
<style>body{font-family:system-ui,sans-serif;background:#141842;color:#eef0ff;margin:0;padding:20px}h1{font-size:22px}label{display:block;margin:14px 0 6px;color:#aeb7f5}
input,select{width:100%;box-sizing:border-box;font-size:18px;padding:12px;border-radius:12px;border:1px solid #3a4180;background:#0a0c22;color:#fff}
button{margin-top:20px;width:100%;font-size:20px;padding:14px;border:0;border-radius:14px;background:#ff9fbd;color:#2a1020;font-weight:700}.c{background:#1f2560;border-radius:16px;padding:16px;margin-top:12px}</style>)";
static void handleRoot() {
  String h = FPSTR(PAGE_HEAD);
  h += "<h1>🐻 ตั้งค่า Pocket Tuna</h1><form method=post action=/save><div class=c><b>Wi-Fi บ้าน</b><label>เลือกเครือข่าย</label><select name=s>" + scanOpts +
       "</select><label>หรือพิมพ์ชื่อ Wi-Fi เอง</label><input name=s2 placeholder='ไม่ต้องใส่ถ้าเลือกด้านบนแล้ว'><label>รหัส Wi-Fi</label><input name=p type=password></div>"
       "<div class=c><b>บัญชี Pocket Tuna (เหมือนในมือถือ)</b><label>ชื่อผู้ใช้</label><input name=u autocapitalize=none value='" + aUser +
       "'><label>PIN 8 หลัก</label><input name=pin inputmode=numeric pattern='[0-9]{8}' maxlength=8></div><button>บันทึกและเชื่อมต่อ</button></form>";
  web->send(200, "text/html; charset=utf-8", h);
}
static void handleSave() {
  pendSsid = web->arg("s2").length() ? web->arg("s2") : web->arg("s");
  pendPass = web->arg("p"); pendUser = web->arg("u"); pendPin = web->arg("pin"); pendSave = true;
  String h = FPSTR(PAGE_HEAD);
  h += "<meta http-equiv=refresh content='6;url=/status'><h1>กำลังเชื่อมต่อ…</h1><p>ดูผลบนหน้าจอ Pocket Tuna ได้เลย</p>";
  web->send(200, "text/html; charset=utf-8", h);
}
static void handleStatus() {
  String h = FPSTR(PAGE_HEAD);
  h += String("<meta http-equiv=refresh content=4><h1>") + NVs.portalMsg + "</h1>";
  web->send(200, "text/html; charset=utf-8", h);
}
static void portalStart() {
  if (web) return;
  int n = WiFi.scanNetworks();
  scanOpts = "";
  for (int i = 0; i < n && i < 20; i++) { String s = WiFi.SSID(i); if (!s.length() || scanOpts.indexOf(">" + s + "<") >= 0) continue; scanOpts += "<option" + String(s == wSsid ? " selected" : "") + ">" + s + "</option>"; }
  WiFi.scanDelete();
  WiFi.mode(WIFI_AP_STA);
  uint8_t mac[6]; WiFi.macAddress(mac);
  char ap[24]; snprintf(ap, sizeof ap, "PocketTuna-%02X%02X", mac[4], mac[5]);
  WiFi.softAP(ap);
  dns = new DNSServer(); dns->start(53, "*", WiFi.softAPIP());
  web = new WebServer(80);
  web->on("/", handleRoot); web->on("/save", HTTP_POST, handleSave); web->on("/status", handleStatus);
  web->on("/hotspot-detect.html", handleRoot); web->on("/generate_204", handleRoot); web->on("/ncsi.txt", handleRoot);
  web->onNotFound([]() { web->sendHeader("Location", "http://192.168.4.1/"); web->send(302, "text/plain", ""); });
  web->begin();
  xSemaphoreTake(nvMux, portMAX_DELAY); NVs.portal = 1; strlcpy(NVs.apName, ap, sizeof NVs.apName); NVs.portalMsg[0] = 0; NVs.ver++; xSemaphoreGive(nvMux);
}
static void portalStop() {
  if (!web) return;
  web->stop(); delete web; web = nullptr; dns->stop(); delete dns; dns = nullptr;
  WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA);
  xSemaphoreTake(nvMux, portMAX_DELAY); NVs.portal = 0; NVs.ver++; xSemaphoreGive(nvMux);
}
static void doPendingSave() {
  pendSave = false;
  setMsg("กำลังต่อ Wi-Fi…");
  WiFi.disconnect(false);
  WiFi.begin(pendSsid.c_str(), pendPass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { dns->processNextRequest(); web->handleClient(); delay(50); }
  if (WiFi.status() != WL_CONNECTED) { setMsg("ต่อ Wi-Fi ไม่ได้ ตรวจรหัสอีกครั้ง"); xSemaphoreTake(nvMux, portMAX_DELAY); NVs.wifi = 3; NVs.ver++; xSemaphoreGive(nvMux); return; }
  wSsid = pendSsid; wPass = pendPass; np.putString("ws", wSsid); np.putString("wp", wPass);
  xSemaphoreTake(nvMux, portMAX_DELAY); NVs.wifi = 2; strlcpy(NVs.ssid, wSsid.c_str(), sizeof NVs.ssid); NVs.ver++; xSemaphoreGive(nvMux);
  configTzTime("ICT-7", "pool.ntp.org", "time.google.com");
  if (pendUser.length()) {
    setMsg("Wi-Fi ได้แล้ว กำลังเข้าบัญชี…");
    String tok, usr, err = loginRpc(pendUser, pendPin, tok, usr);
    if (err.length()) { setMsg(err.c_str()); xSemaphoreTake(nvMux, portMAX_DELAY); NVs.acct = 2; NVs.ver++; xSemaphoreGive(nvMux); return; }
    aUser = usr; aTok = tok; np.putString("au", aUser); np.putString("at", aTok); loginChanged = true;
    xSemaphoreTake(nvMux, portMAX_DELAY); NVs.acct = 1; strlcpy(NVs.user, aUser.c_str(), sizeof NVs.user); NVs.ver++; xSemaphoreGive(nvMux);
  }
  setMsg("เชื่อมต่อสำเร็จ!");
  syncReq = true; portalStopAt = millis() + 25000;
}

static void netTask(void *) {
  np.begin("net", false);
  wSsid = np.getString("ws", ""); wPass = np.getString("wp", ""); aUser = np.getString("au", ""); aTok = np.getString("at", "");
  xSemaphoreTake(nvMux, portMAX_DELAY);
  strlcpy(NVs.ssid, wSsid.c_str(), sizeof NVs.ssid); strlcpy(NVs.user, aUser.c_str(), sizeof NVs.user);
  NVs.acct = aTok.length() ? 1 : 0; NVs.wifi = wSsid.length() ? 1 : 0; NVs.ver++;
  xSemaphoreGive(nvMux);
  WiFi.mode(WIFI_STA); WiFi.setSleep(true);
  if (wSsid.length()) WiFi.begin(wSsid.c_str(), wPass.c_str());
  bool timeSet = false; uint32_t lastTry = millis(); bool wasConn = false;
  for (;;) {
    NetCmd c;
    while (xQueueReceive(netQ, &c, 0) == pdTRUE) {
      if (c.cmd == NC_PORTAL) portalStart();
      else if (c.cmd == NC_PORTAL_STOP) portalStop();
      else if (c.cmd == NC_SYNC) syncReq = true;
      else if (c.cmd == NC_LOGOUT) { aTok = ""; np.remove("at"); haveDoc = false; xSemaphoreTake(nvMux, portMAX_DELAY); NVs.acct = 0; NVs.ntodo = NVs.nev = 0; NVs.ver++; xSemaphoreGive(nvMux); }
      else if ((c.cmd == NC_TODO || c.cmd == NC_WATER) && nOps < 16) { ops[nOps].cmd = c.cmd; strlcpy(ops[nOps].arg, c.arg, sizeof ops[nOps].arg); nOps++; syncReq = true; }
    }
    if (web) { dns->processNextRequest(); web->handleClient(); if (pendSave) doPendingSave(); if (portalStopAt && millis() > portalStopAt) { portalStopAt = 0; portalStop(); } }
    bool conn = WiFi.status() == WL_CONNECTED;
    if (conn != wasConn) {
      wasConn = conn;
      xSemaphoreTake(nvMux, portMAX_DELAY); NVs.wifi = conn ? 2 : (wSsid.length() ? 1 : 0); NVs.ver++; xSemaphoreGive(nvMux);
      if (conn) { configTzTime("ICT-7", "pool.ntp.org", "time.google.com"); syncReq = true; }
    }
    if (!conn && wSsid.length() && !web && millis() - lastTry > 30000) { lastTry = millis(); WiFi.disconnect(false); WiFi.begin(wSsid.c_str(), wPass.c_str()); }
    if (conn && !timeSet && time(nullptr) > 1700000000) { timeSet = true; ntpLocal = time(nullptr) + 7 * 3600; }
    if (conn && timeSet && millis() % 3600000 < 60) timeSet = false;   // re-read NTP about hourly
    if (conn && aTok.length() && (syncReq || millis() - lastSync > 300000)) { syncReq = false; lastSync = millis(); doSync(); }
    if (conn && aTok.length() && petOut) {
      xSemaphoreTake(nvMux, portMAX_DELAY); String *o = petOut; petOut = nullptr; xSemaphoreGive(nvMux);
      String body = "{\"p_user\":" + jstr(aUser) + ",\"p_token\":" + jstr(aTok) + "," + *o + "}", r;
      rpc("tama_save", body, r); delete o;
    }
    vTaskDelay(pdMS_TO_TICKS(web ? 5 : 50));
  }
}
static void netInit() {
  nvMux = xSemaphoreCreateMutex();
  netQ = xQueueCreate(16, sizeof(NetCmd));
  xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 1, nullptr, 0);
}
