// Pocket Tuna network task: Wi-Fi, setup hotspot (captive portal), NTP, account sync with Supabase.
// Runs on core 0; publishes a NetView snapshot that the UI copies each frame.
#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <HTTPUpdate.h>
#include <esp_wifi.h>
#define OTA_BASE "https://supharoekbank-cmd.github.io/pocket-tuna/flash/"
#include <ArduinoJson.h>
#include "mbedtls/base64.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
// breadcrumbs that survive a crash/reboot (not cleared at reset)
RTC_NOINIT_ATTR char bcNet[40]; RTC_NOINIT_ATTR char bcUi[40]; RTC_NOINIT_ATTR uint32_t bcMagic, bcBoots;
static void crumb(const char *s) { strlcpy(bcNet, s, sizeof bcNet); }

#define SB_URL "https://ltqbquaazmspeludhabx.supabase.co"
#define SB_KEY "sb_publishable_plLi9gVBXrKLe-8TUZY-gw_8Dt-Nh-B"

static NetView NVs;                 // staging copy owned by the net task
static SemaphoreHandle_t nvMux;
static volatile uint32_t ntpLocal = 0;   // set when NTP gives a time (local seconds)
struct NetCmd { int cmd; char arg[200]; };
static QueueHandle_t netQ;
static Preferences np;
static String wSsid, wPass, aUser, aTok;
volatile uint32_t otaRebootAt = 0;   // UI saves the pet, then restarts
static WebServer *web = nullptr;
static DNSServer *dns = nullptr;
static String scanOpts;
static String pendSsid, pendPass, pendUser, pendPin; static bool pendSave = false;
static uint32_t portalStopAt = 0;
static JsonDocument appsDoc; static bool haveDoc = false;
struct PendOp { int cmd; char arg[200]; };
static PendOp ops[16]; static int nOps = 0;
static uint32_t lastSync = 0; static bool syncReq = true;
static String *petIn = nullptr, *petOut = nullptr;   // pet save exchange with the UI thread
static volatile bool loginChanged = false;
static volatile bool adoptReq = false;   // the server keeps another pet as current (other_pet): take it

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
static void knownRemember(const String &ss, const String &pw);
template <typename T> static String jsonOf(const T &v) { String o; serializeJson(v, o); return o; }   // serializeJson(v, str) replaces str, never appends
static void setMsg(const char *m) { xSemaphoreTake(nvMux, portMAX_DELAY); strncpy(NVs.portalMsg, m, sizeof(NVs.portalMsg) - 1); NVs.ver++; xSemaphoreGive(nvMux); }

static void localDate(char *o, int addDays = 0) {
  time_t t = time(nullptr) + 7 * 3600 + addDays * 86400; struct tm g; gmtime_r(&t, &g);
  sprintf(o, "%04d-%02d-%02d", g.tm_year + 1900, g.tm_mon + 1, g.tm_mday);
}

static void diagStat() {
  NVs.dHeap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL); NVs.dHeapMin = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  NVs.dStackMin = uxTaskGetStackHighWaterMark(nullptr);
  if (WiFi.status() == WL_CONNECTED) { NVs.dRssi = WiFi.RSSI(); strlcpy(NVs.dIp, WiFi.localIP().toString().c_str(), sizeof NVs.dIp); } else NVs.dIp[0] = 0;
}
static volatile uint16_t rpcCount;
static int rpc(const char *fn, const String &body, String &out) {
  rpcCount++; char cb[40]; snprintf(cb, sizeof cb, "rpc %s", fn); crumb(cb);
  int code = -1;
  {
    NetworkClientSecure cli; cli.setInsecure(); cli.setHandshakeTimeout(15);
    HTTPClient http; http.setTimeout(12000); http.setReuse(false);
    if (http.begin(cli, String(SB_URL) + (fn[0] == '/' ? "" : "/rest/v1/rpc/") + fn)) {
      http.addHeader("apikey", SB_KEY); http.addHeader("Content-Type", "application/json");
      code = http.POST(body);
      if (code > 0) out = http.getString();
      http.end();
    }
  }
  snprintf(cb, sizeof cb, "หลัง %s", fn); crumb(cb);
  xSemaphoreTake(nvMux, portMAX_DELAY);
  strlcpy(NVs.dFn, fn + (strncmp(fn, "tama_", 5) ? 0 : 5), sizeof NVs.dFn); NVs.dCode = code;
  if (code == 200) NVs.dOk++; else NVs.dFail++;
  diagStat(); NVs.ver++;
  xSemaphoreGive(nvMux);
  return code;
}

// ---- battery log: one record per 10 min, sent in batches (tama_diag k:"bat")
// [t, pct0, pct1, mv0, mv1, screenOnS, dimS, chargingS, usbS, wifiS, brightness%, requests, frames, avgFrameMs, lightSleepS]
struct BattRec { uint32_t t; uint8_t p0, p1; uint16_t mv0, mv1, onS, dimS, chgS, usbS, wS; uint8_t bri; uint16_t nReq, frames, frameMs, slpS; };
static BattRec bRing[36]; static int bN = 0; static BattRec bCur; static uint32_t bStart = 0, bLastSend = 0, bLastSec = 0;
static volatile uint32_t slpMs = 0;          // time spent in light sleep (UI loop)
static volatile bool netNapping = false;     // Wi-Fi radio is off (screen-off nap)
static char railInfo[96] = "";               // PMU rails at boot, for the diag record
static void battTick() {   // UI loop, cheap: once a second
  uint32_t now = millis(); if (bLastSec && now - bLastSec < 1000) return;
  uint32_t secs = bLastSec ? (now - bLastSec) / 1000 : 0; bLastSec = now - (bLastSec ? (now - bLastSec) % 1000 : 0);
  BattInfo b; pt_batt(b); if (!b.ok) return;
  if (!bStart) { memset(&bCur, 0, sizeof bCur); bCur.t = time(nullptr); bCur.p0 = b.pct; bCur.mv0 = b.mv; bStart = now; rpcCount = 0; frN = 0; frMsSum = 0; return; }
  if (ptScreenOn) bCur.onS += secs; if (ptDimmed) bCur.dimS += secs; if (b.chg) bCur.chgS += secs; if (b.usb) bCur.usbS += secs; if (WiFi.status() == WL_CONNECTED && !netNapping) bCur.wS += secs;
  bCur.slpS += slpMs / 1000; slpMs %= 1000;
  if (now - bStart >= 600000UL) {
    bCur.p1 = b.pct; bCur.mv1 = b.mv; bCur.bri = CFG.bri; bCur.nReq = rpcCount; bCur.frames = frN; bCur.frameMs = frN ? frMsSum / frN : 0;
    xSemaphoreTake(nvMux, portMAX_DELAY);
    if (bN >= 36) { memmove(bRing, bRing + 1, sizeof(BattRec) * 35); bN = 35; }
    bRing[bN++] = bCur;
    xSemaphoreGive(nvMux);
    memset(&bCur, 0, sizeof bCur); bCur.t = time(nullptr); bCur.p0 = b.pct; bCur.mv0 = b.mv; bStart = now; rpcCount = 0; frN = 0; frMsSum = 0;
  }
}
static void battSend() {   // net task: every 30 min (or when the buffer is getting full)
  if (!aUser.length() || (bN < 3 && !(bN && millis() - bLastSend > 3600000UL))) return;
  if (bN < 30 && bLastSend && millis() - bLastSend < 1800000UL) return;
  BattRec tmp[36]; int n;
  xSemaphoreTake(nvMux, portMAX_DELAY); n = bN; memcpy(tmp, bRing, sizeof(BattRec) * n); xSemaphoreGive(nvMux);
  JsonDocument d; d["k"] = "bat"; d["u"] = aUser; d["v"] = FW_VER;
  JsonArray r = d["r"].to<JsonArray>();
  for (int i = 0; i < n; i++) { BattRec &q = tmp[i]; JsonArray x = r.add<JsonArray>();
    x.add(q.t); x.add(q.p0); x.add(q.p1); x.add(q.mv0); x.add(q.mv1); x.add(q.onS); x.add(q.dimS); x.add(q.chgS); x.add(q.usbS); x.add(q.wS); x.add(q.bri); x.add(q.nReq); x.add(q.frames); x.add(q.frameMs); x.add(q.slpS); }
  String b = "{\"p\":" + jsonOf(d) + "}", o;
  bLastSend = millis();
  if (rpc("tama_diag_log", b, o) == 200) { xSemaphoreTake(nvMux, portMAX_DELAY); memmove(bRing, bRing + n, sizeof(BattRec) * (bN - n)); bN -= n; xSemaphoreGive(nvMux); }
}

static void setSync(const char *m) { xSemaphoreTake(nvMux, portMAX_DELAY); strlcpy(NVs.dSync, m, sizeof NVs.dSync); NVs.ver++; xSemaphoreGive(nvMux); }
static String jstr(const String &s) { JsonDocument d; d.set(s); String o; serializeJson(d, o); return o; }
// ids like the web's uid(): ms time in base 36 + 4 random base-36 chars
// (Arduino's String(n, 36) is "" on ESP32: its ultoa only does bases 2..16)
static String uid36() {
  static const char D[] = "0123456789abcdefghijklmnopqrstuvwxyz";
  char t[16], b[24]; int k = 0, n = 0; uint64_t v = (uint64_t)time(nullptr) * 1000ULL + millis() % 1000;
  do { t[k++] = D[v % 36]; v /= 36; } while (v && k < 15);
  while (k) b[n++] = t[--k];
  for (int i = 0; i < 4; i++) b[n++] = D[esp_random() % 36];
  b[n] = 0; return String(b);
}

// ---- build the UI view from the apps JSON
static void u8cpy(char *d, const char *s, size_t n) {   // strlcpy that never cuts a UTF-8 character in half
  strlcpy(d, s, n); size_t l = strlen(d);
  if (l == n - 1) { size_t k = l; while (k > 0 && ((uint8_t)d[k - 1] & 0xC0) == 0x80) k--; if (k > 0 && ((uint8_t)d[k - 1] & 0x80)) { uint8_t c = d[k - 1]; size_t need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1; if (l - (k - 1) < need) d[k - 1] = 0; } }
}
static void buildView() {
  xSemaphoreTake(nvMux, portMAX_DELAY);
  NVs.ntodo = 0; NVs.nev = 0;
  JsonArray td = appsDoc["todo"].as<JsonArray>();
  for (JsonObject t : td) {
    if (NVs.ntodo >= 24) break;
    NetTodo &o = NVs.todo[NVs.ntodo++];
    strlcpy(o.id, t["id"] | "", sizeof o.id); u8cpy(o.t, t["t"] | "", sizeof o.t);
    strlcpy(o.tm, t["tm"] | "", sizeof o.tm); strlcpy(o.due, t["due"] | "", sizeof o.due); o.done = t["done"] | false;
  }
  char today[12], from[12]; localDate(today); localDate(from, -7);
  JsonArray ev = appsDoc["ev"].as<JsonArray>();
  for (JsonObject e : ev) {
    const char *d = e["d"] | "";
    if (strcmp(d, from) < 0) continue;
    if (NVs.nev >= 24) break;
    NetEv &o = NVs.ev[NVs.nev++];
    strlcpy(o.id, e["id"] | "", sizeof o.id); u8cpy(o.t, e["t"] | "", sizeof o.t); strlcpy(o.d, d, sizeof o.d); strlcpy(o.tm, e["tm"] | "", sizeof o.tm);
  }
  // sort events by date+time
  for (int i = 1; i < NVs.nev; i++) for (int j = i; j > 0; j--) {
    NetEv &a = NVs.ev[j - 1], &b = NVs.ev[j];
    int c = strcmp(a.d, b.d); if (c == 0) c = strcmp(a.tm[0] ? a.tm : "00:00", b.tm[0] ? b.tm : "00:00");
    if (c > 0) { NetEv t = a; a = b; b = t; } else break;
  }
  JsonObject w = appsDoc["water"];
  NVs.waterCup = w["cup"] | 250; NVs.waterGoal = w["goal"] | 2000; NVs.waterToday = w["log"][today] | 0;
  for (int i = 0; i < 7; i++) { char dk[12]; localDate(dk, i - 6); NVs.wlog[i] = w["log"][dk] | 0; }
  NVs.nal = 0;
  for (JsonObject a : appsDoc["alarms"].as<JsonArray>()) {
    if (NVs.nal >= 12) break;
    NetAl &o = NVs.al[NVs.nal++]; memset(&o, 0, sizeof o);
    strlcpy(o.id, a["id"] | "", sizeof o.id); strlcpy(o.tm, a["tm"] | "07:00", sizeof o.tm); u8cpy(o.l, a["l"] | "", sizeof o.l); o.on = a["on"] | false;
    for (int dd : a["days"].as<JsonArray>()) if (dd >= 0 && dd < 7) o.days |= 1 << dd;
  }
  NVs.ver++;
  xSemaphoreGive(nvMux);
}
static void applyOne(const PendOp &op) {
  char today[12]; localDate(today);
  if (!appsDoc["water"].is<JsonObject>()) { appsDoc["water"]["cup"] = 250; appsDoc["water"]["goal"] = 2000; }
  if (!appsDoc["alarms"].is<JsonArray>()) appsDoc["alarms"].to<JsonArray>();
  switch (op.cmd) {
    case NC_TODO:
      for (JsonObject t : appsDoc["todo"].as<JsonArray>()) if (!strcmp(t["id"] | "", op.arg)) {
        bool d = !(t["done"] | false); t["done"] = d;
        if (d) t["doneAt"] = (uint64_t)time(nullptr) * 1000ULL; else t["doneAt"] = 0;
      }
      break;
    case NC_WATER: { int cup = appsDoc["water"]["cup"] | 250, v = appsDoc["water"]["log"][today] | 0; v += atoi(op.arg) * cup; if (v < 0) v = 0; appsDoc["water"]["log"][today] = v; break; }
    case NC_TODO_CLR: { JsonArray t = appsDoc["todo"]; for (int i = t.size() - 1; i >= 0; i--) if (t[i]["done"] | false) t.remove(i); break; }
    case NC_CUP: appsDoc["water"]["cup"] = atoi(op.arg); break;
    case NC_GOAL: { int g = (appsDoc["water"]["goal"] | 2000) + atoi(op.arg); appsDoc["water"]["goal"] = g < 500 ? 500 : g > 6000 ? 6000 : g; break; }
    case NC_AL_TOG: for (JsonObject a : appsDoc["alarms"].as<JsonArray>()) if (!strcmp(a["id"] | "", op.arg)) a["on"] = !(a["on"] | false); break;
    case NC_AL_DEL: { JsonArray t = appsDoc["alarms"]; for (int i = t.size() - 1; i >= 0; i--) if (!strcmp(t[i]["id"] | "", op.arg)) t.remove(i); break; }
    case NC_EV_DEL: { JsonArray t = appsDoc["ev"]; for (int i = t.size() - 1; i >= 0; i--) if (!strcmp(t[i]["id"] | "", op.arg)) t.remove(i); break; }
    case NC_TODO_ADD: case NC_EV_ADD: {   // "id\x1ftext\x1fdate\x1ftime" (todo: due date)
      char f[4][128] = {}; int k = 0; const char *p = op.arg;
      while (k < 4) { const char *q = strchr(p, 0x1f); size_t n = q ? (size_t)(q - p) : strlen(p); if (n > 127) n = 127; memcpy(f[k], p, n); f[k][n] = 0; k++; if (!q) break; p = q + 1; }
      if (!f[1][0]) break;
      const char *key = op.cmd == NC_TODO_ADD ? "todo" : "ev";
      if (!appsDoc[key].is<JsonArray>()) appsDoc[key].to<JsonArray>();
      if (f[0][0]) for (JsonObject x : appsDoc[key].as<JsonArray>()) if (!strcmp(x["id"] | "", f[0])) return;   // already there
      JsonObject t = appsDoc[key].as<JsonArray>().add<JsonObject>();
      t["id"] = f[0][0] ? String(f[0]) : uid36(); t["t"] = f[1];
      if (op.cmd == NC_TODO_ADD) { t["due"] = f[2]; t["tm"] = f[3]; t["done"] = false; t["doneAt"] = 0; t["ts"] = (uint64_t)time(nullptr) * 1000ULL; }
      else { t["d"] = f[2]; t["tm"] = f[3]; }
      break; }
    case NC_AL_SAVE: {   // "id|HH:MM|mask"
      char id[24] = "", tm[6] = "07:00"; int mask = 127; const char *p = op.arg, *q = strchr(p, '|');
      if (q) { size_t n = q - p; if (n > 22) n = 22; memcpy(id, p, n); id[n] = 0; strlcpy(tm, q + 1, sizeof tm); const char *r = strchr(q + 1, '|'); if (r) mask = atoi(r + 1); }
      JsonObject a;
      if (id[0]) for (JsonObject x : appsDoc["alarms"].as<JsonArray>()) if (!strcmp(x["id"] | "", id)) a = x;
      if (a.isNull()) { a = appsDoc["alarms"].as<JsonArray>().add<JsonObject>(); a["id"] = id[0] ? String(id) : uid36(); a["l"] = ""; }
      a["tm"] = tm; a["on"] = true; JsonArray d = a["days"].to<JsonArray>(); for (int i = 0; i < 7; i++) if (mask >> i & 1) d.add(i);
      break; }
  }
}
static bool fixIds() {   // give an id to items saved without one (older board firmware made empty ids)
  bool ch = false;
  for (const char *key : {"todo", "ev", "alarms"}) for (JsonObject x : appsDoc[key].as<JsonArray>()) {
    const char *id = x["id"] | ""; if (!id[0]) { x["id"] = uid36(); ch = true; }
  }
  return ch;
}
static bool applyOps() {
  if (!nOps) return false;
  for (int i = 0; i < nOps; i++) applyOne(ops[i]);
  nOps = 0;
  appsDoc["ts"] = (uint64_t)time(nullptr) * 1000ULL;
  return true;
}
static void calClean(char *d, const char *s, size_t n) {   // drop zero-width characters the board font doesn't have
  char t[200]; size_t k = 0;
  for (const uint8_t *p = (const uint8_t *)s; *p && k < sizeof t - 1; p++) {
    if (p[0] == 0xE2 && p[1] == 0x80 && (p[2] >= 0x8B && p[2] <= 0x8F)) { p += 2; continue; }
    if (p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) { p += 2; continue; }
    t[k++] = *p;
  }
  t[k] = 0; u8cpy(d, t, n);
}
static void loadCal() {
  JsonDocument q; q["user"] = aUser; q["token"] = aTok; String body; serializeJson(q, body);
  String out; int code = rpc("/functions/v1/cal-sync", body, out);
  if (code != 200) return;
  JsonDocument r; if (deserializeJson(r, out) || !(r["ok"] | false)) return;
  xSemaphoreTake(nvMux, portMAX_DELAY);
  NVs.calLinked = !(r["none"] | false); NVs.ncal = 0; strlcpy(NVs.calErr, r["err"] | "", sizeof NVs.calErr);
  for (JsonObject e : r["ev"].as<JsonArray>()) {
    if (NVs.ncal >= 40) break;
    NetCal &c = NVs.cal[NVs.ncal++];
    calClean(c.t, e["t"] | "", sizeof c.t); strlcpy(c.d, e["d"] | "", sizeof c.d); strlcpy(c.tm, e["tm"] | "", sizeof c.tm);
  }
  NVs.calAt = time(nullptr); NVs.ver++;
  xSemaphoreGive(nvMux);
}
static bool doSync() {
  if (!aTok.length() || WiFi.status() != WL_CONNECTED) return false;
  NVs.syncing = 1; publish();
  String out, body = "{\"p_user\":" + jstr(aUser) + ",\"p_token\":" + jstr(aTok) + "}";
  int code = rpc("tama_apps_get", body, out);
  bool ok = false;
  char sm[40]; snprintf(sm, sizeof sm, "apps %d", code); setSync(sm);
  if (code == 200) {
    JsonDocument r;
    DeserializationError de = deserializeJson(r, out);
    if (de) { snprintf(sm, sizeof sm, "อ่าน apps ไม่ได้ %s (%u)", de.c_str(), (unsigned)out.length()); setSync(sm); }
    else if (!(r["ok"] | false)) { snprintf(sm, sizeof sm, "apps ปฏิเสธ: %s", (const char *)(r["err"] | "?")); setSync(sm); }
    if (!de && (r["ok"] | false)) {
      crumb("apps ok");
      if (r["apps"].is<JsonObject>()) appsDoc.set(r["apps"]); else appsDoc.to<JsonObject>();
      haveDoc = true; ok = true;
      bool fixed = fixIds(); if (fixed) appsDoc["ts"] = (uint64_t)time(nullptr) * 1000ULL;
      if (applyOps() || fixed) {
        String sb = "{\"p_user\":" + jstr(aUser) + ",\"p_token\":" + jstr(aTok) + ",\"p_apps\":" + jsonOf(appsDoc) + "}";
        String o2; rpc("tama_apps_save", sb, o2);
      }
      crumb("buildView"); buildView(); crumb("load");
      String po; int lc = rpc("tama_load", body, po); snprintf(sm, sizeof sm, "apps ok · load %d (%u)", lc, (unsigned)po.length()); setSync(sm);
      if (lc == 200) { xSemaphoreTake(nvMux, portMAX_DELAY); delete petIn; petIn = new String(po); xSemaphoreGive(nvMux); }
      crumb("cal"); loadCal();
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
  wSsid = pendSsid; wPass = pendPass; np.putString("ws", wSsid); np.putString("wp", wPass); knownRemember(wSsid, wPass);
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


// ---- friends + walkie
static int32_t wtLastId = -1; static uint32_t lastInbox = 0, lastContacts = 0; static uint32_t playClearAt = 0;
static String authBody() { return "\"p_user\":" + jstr(aUser) + ",\"p_token\":" + jstr(aTok); }
static void loadFriends() {
  NVs.socBusy = 1; publish();
  String out; int code = rpc("tama_friends", "{}", out);
  if (code == 200) {
    JsonDocument r;
    if (!deserializeJson(r, out) && r.is<JsonArray>()) {
      xSemaphoreTake(nvMux, portMAX_DELAY);
      NVs.nfr = 0;
      for (JsonObject x : r.as<JsonArray>()) {
        JsonObject sm = x["s"]; if (sm.isNull() || !strlen(sm["n"] | "")) continue;
        if (NVs.nfr >= 30) break;
        Friend &f = NVs.fr[NVs.nfr++]; memset(&f, 0, sizeof f);
        strlcpy(f.k, x["k"] | "", sizeof f.k); strlcpy(f.u, x["u"] | "", sizeof f.u); f.likes = x["l"] | 0;
        strlcpy(f.n, sm["n"] | "", sizeof f.n); strlcpy(f.sp, sm["sp"] | "cat", sizeof f.sp); strlcpy(f.mood, sm["mood"] | "happy", sizeof f.mood);
        strlcpy(f.h, sm["h"] | "", sizeof f.h); strlcpy(f.s, sm["s"] | "", sizeof f.s); strlcpy(f.a, sm["a"] | "", sizeof f.a); f.dead = sm["dead"] | false;
      }
      NVs.ver++; xSemaphoreGive(nvMux);
    }
  }
  NVs.socBusy = 0; publish();
}
static void loadContacts() {
  lastContacts = millis();
  String out; if (rpc("tama_wt_contacts", "{" + authBody() + "}", out) != 200) return;
  JsonDocument r; if (deserializeJson(r, out) || !(r["ok"] | false)) return;
  xSemaphoreTake(nvMux, portMAX_DELAY);
  NVs.ncon = 0; NVs.wtUnread = 0;
  for (JsonObject c : r["list"].as<JsonArray>()) {
    if (NVs.ncon >= 12) break;
    Contact &o = NVs.con[NVs.ncon++]; memset(&o, 0, sizeof o);
    strlcpy(o.u, c["u"] | "", sizeof o.u); strlcpy(o.name, c["name"] | (c["u"] | ""), sizeof o.name); strlcpy(o.sp, c["sp"] | "cat", sizeof o.sp);
    o.st = (c["st"] | "c")[0]; o.unread = c["unread"] | 0; NVs.wtUnread += o.unread;
  }
  NVs.ver++; xSemaphoreGive(nvMux);
}
static void loadThread(const char *other) {
  NVs.socBusy = 1; publish();
  String out; int code = rpc("tama_wt_thread", "{" + authBody() + ",\"p_other\":" + jstr(other) + "}", out);
  if (code == 200) {
    JsonDocument r;
    if (!deserializeJson(r, out) && (r["ok"] | false)) {
      xSemaphoreTake(nvMux, portMAX_DELAY);
      NVs.nth = 0;
      for (JsonObject m : r["list"].as<JsonArray>()) { if (NVs.nth >= 12) break; WtMsg &w = NVs.th[NVs.nth++]; w.id = m["id"] | 0; w.me = m["me"] | false; w.heard = m["heard"] | false; w.secs = m["secs"] | 0.0; }
      NVs.ver++; xSemaphoreGive(nvMux);
    }
  }
  NVs.socBusy = 0; publish();
}
static void pollInbox() {
  lastInbox = millis();
  String out; if (rpc("tama_wt_inbox", "{" + authBody() + ",\"p_after\":" + String(wtLastId < 0 ? 0 : wtLastId) + "}", out) != 200) return;
  JsonDocument r; if (deserializeJson(r, out) || !(r["ok"] | false)) return;
  bool fresh = false; String name;
  for (JsonObject m : r["list"].as<JsonArray>()) { int32_t id = m["id"] | 0; if (wtLastId >= 0 && id > wtLastId && !(m["heard"] | false)) { fresh = true; name = (const char *)(m["name"] | ""); } if (id > wtLastId) wtLastId = id; }
  if (wtLastId < 0) wtLastId = 0;
  if (fresh) { xSemaphoreTake(nvMux, portMAX_DELAY); NVs.wtNewSeq++; strlcpy(NVs.wtNewName, name.c_str(), sizeof NVs.wtNewName); NVs.ver++; xSemaphoreGive(nvMux); loadContacts(); }
}
static void playMsg(int32_t id) {
  NVs.playId = id; publish();
  String out; if (rpc("tama_wt_get", "{" + authBody() + ",\"p_id\":" + String(id) + "}", out) != 200) { NVs.playId = 0; publish(); return; }
  JsonDocument r; if (deserializeJson(r, out) || !(r["ok"] | false)) { NVs.playId = 0; publish(); return; }
  const char *b64 = r["b64"] | ""; size_t bl = strlen(b64), n = 0;
  uint8_t *raw = (uint8_t *)ps_malloc(bl * 3 / 4 + 8); if (!raw) return;
  if (mbedtls_base64_decode(raw, bl * 3 / 4 + 8, &n, (const uint8_t *)b64, bl) != 0 || n < 44 || memcmp(raw, "RIFF", 4)) { free(raw); toast("เล่นเสียงนี้ไม่ได้"); NVs.playId = 0; publish(); return; }
  // parse WAV chunks
  int ch = 1, rate = 16000, bits = 16; size_t pos = 12, dpos = 0, dlen = 0;
  while (pos + 8 <= n) { uint32_t cl = raw[pos + 4] | raw[pos + 5] << 8 | raw[pos + 6] << 16 | raw[pos + 7] << 24;
    if (!memcmp(raw + pos, "fmt ", 4)) { ch = raw[pos + 10]; rate = raw[pos + 12] | raw[pos + 13] << 8 | raw[pos + 14] << 16; bits = raw[pos + 22]; }
    else if (!memcmp(raw + pos, "data", 4)) { dpos = pos + 8; dlen = cl; break; }
    pos += 8 + cl + (cl & 1); }
  if (!dpos || bits != 16) { free(raw); NVs.playId = 0; publish(); return; }
  if (dpos + dlen > n) dlen = n - dpos;
  int16_t *src = (int16_t *)(raw + dpos); uint32_t frames = dlen / 2 / ch, outN = (uint64_t)frames * 16000 / rate;
  int16_t *pcm = (int16_t *)ps_malloc(outN * 2 + 2);
  for (uint32_t i = 0; i < outN; i++) { uint32_t f = (uint64_t)i * rate / 16000; int v = 0; for (int c = 0; c < ch; c++) v += src[f * ch + c]; pcm[i] = v / ch; }
  free(raw);
  while (playBuf) vTaskDelay(10);
  audioPlay(pcm, outN);
  playClearAt = millis() + outN / 16 + 300;
}
static void sendRec(const char *to) {
  uint32_t n = recLen; if (n < 16000 * 7 / 10) return;
  NVs.wtSending = 1; publish();
  uint32_t dataBytes = n * 2; uint8_t *wav = (uint8_t *)ps_malloc(44 + dataBytes);
  auto w32 = [&](int o, uint32_t v) { wav[o] = v; wav[o + 1] = v >> 8; wav[o + 2] = v >> 16; wav[o + 3] = v >> 24; };
  memcpy(wav, "RIFF", 4); w32(4, 36 + dataBytes); memcpy(wav + 8, "WAVEfmt ", 8); w32(16, 16); wav[20] = 1; wav[21] = 0; wav[22] = 1; wav[23] = 0;
  w32(24, 16000); w32(28, 32000); wav[32] = 2; wav[33] = 0; wav[34] = 16; wav[35] = 0; memcpy(wav + 36, "data", 4); w32(40, dataBytes);
  memcpy(wav + 44, recBuf, dataBytes);
  size_t blen = 0; mbedtls_base64_encode(nullptr, 0, &blen, wav, 44 + dataBytes);
  char *b64 = (char *)ps_malloc(blen + 1); mbedtls_base64_encode((uint8_t *)b64, blen + 1, &blen, wav, 44 + dataBytes); b64[blen] = 0; free(wav);
  String body; body.reserve(blen + 300);
  body = "{" + authBody() + ",\"p_to\":" + jstr(to) + ",\"p_mime\":\"audio/wav\",\"p_secs\":" + String(n / 16000.0f, 1) + ",\"p_audio\":\"";
  body += b64; body += "\"}"; free(b64);
  String out; int code = rpc("tama_wt_send", body, out);
  bool ok = code == 200 && (out.indexOf("\"ok\": true") >= 0 || out.indexOf("\"ok\":true") >= 0);
  NVs.wtSending = 0; publish();
  toast(ok ? "ส่งเสียงแล้ว" : "ส่งไม่สำเร็จ");
  if (ok) {   // ask the server to send a push notification to the receiver's phone (same as the web)
    NetworkClientSecure cli; cli.setInsecure(); HTTPClient http; http.setTimeout(8000);
    if (http.begin(cli, String(SB_URL) + "/functions/v1/pet-push")) {
      http.addHeader("apikey", SB_KEY); http.addHeader("Authorization", String("Bearer ") + SB_KEY); http.addHeader("Content-Type", "application/json");
      http.POST("{\"kind\":\"wt\",\"user\":" + jstr(aUser) + ",\"token\":" + jstr(aTok) + ",\"to\":" + jstr(to) + "}"); http.end();
    }
  }
  loadThread(to);
}


// ---- add tasks / appointments (or a new pet's name) by voice: recording -> pet-voice (mode add) -> ops
static const char *TH_MON[12] = {"ม.ค.", "ก.พ.", "มี.ค.", "เม.ย.", "พ.ค.", "มิ.ย.", "ก.ค.", "ส.ค.", "ก.ย.", "ต.ค.", "พ.ย.", "ธ.ค."};
static char *recB64(uint32_t n) {   // recorded PCM -> base64 WAV (PSRAM, caller frees)
  uint32_t dataBytes = n * 2; uint8_t *wav = (uint8_t *)ps_malloc(44 + dataBytes); if (!wav) return nullptr;
  auto w32 = [&](int o, uint32_t v) { wav[o] = v; wav[o + 1] = v >> 8; wav[o + 2] = v >> 16; wav[o + 3] = v >> 24; };
  memcpy(wav, "RIFF", 4); w32(4, 36 + dataBytes); memcpy(wav + 8, "WAVEfmt ", 8); w32(16, 16); wav[20] = 1; wav[21] = 0; wav[22] = 1; wav[23] = 0;
  w32(24, 16000); w32(28, 32000); wav[32] = 2; wav[33] = 0; wav[34] = 16; wav[35] = 0; memcpy(wav + 36, "data", 4); w32(40, dataBytes);
  memcpy(wav + 44, recBuf, dataBytes);
  size_t blen = 0; mbedtls_base64_encode(nullptr, 0, &blen, wav, 44 + dataBytes);
  char *b64 = (char *)ps_malloc(blen + 1); if (!b64) { free(wav); return nullptr; }
  mbedtls_base64_encode((uint8_t *)b64, blen + 1, &blen, wav, 44 + dataBytes); b64[blen] = 0; free(wav);
  return b64;
}
static void vBusySet(uint8_t v) { xSemaphoreTake(nvMux, portMAX_DELAY); NVs.vBusy = v; NVs.ver++; xSemaphoreGive(nvMux); }
static void voiceAdd(const char *arg) {   // arg: "todo", "ev|YYYY-MM-DD" (day shown on the schedule) or "name"
  bool ev = !strncmp(arg, "ev", 2), nm = !strcmp(arg, "name"); const char *day = ev && arg[2] == '|' ? arg + 3 : "";
  uint32_t n = recLen; if (n < 16000 * 4 / 10) { vBusySet(0); return; }
  vBusySet(1);
  char *b64 = recB64(n); if (!b64) { vBusySet(0); toast("หน่วยความจำไม่พอ ลองใหม่"); return; }
  String body; body.reserve(strlen(b64) + 300);
  body = "{\"mode\":\"add\",\"kind\":\""; body += ev ? "ev" : nm ? "name" : "todo"; body += "\",\"day\":" + jstr(day) + ",\"user\":" + jstr(aUser) + ",\"token\":" + jstr(aTok) + ",\"audio\":{\"mime\":\"audio/wav\",\"b64\":\"";
  body += b64; body += "\"}}"; free(b64);
  String out; int code = rpc("/functions/v1/pet-voice", body, out); body = String();
  vBusySet(0);
  JsonDocument r;
  if (code != 200 || deserializeJson(r, out)) { toast(code == 200 ? "ฟังไม่สำเร็จ ลองใหม่" : "เน็ตช้า ลองใหม่อีกครั้ง"); return; }
  if (!(r["ok"] | false)) { toast(!strcmp(r["err"] | "", "auth") ? "เข้าบัญชีใหม่อีกครั้งนะ" : "ฟังไม่สำเร็จ ลองใหม่"); return; }
  JsonArray items = r["items"].as<JsonArray>();
  if ((items.isNull() || !items.size()) && r["item"].is<JsonObject>()) { items = r["items"].to<JsonArray>(); items.add(r["item"]); }
  if (items.isNull() || !items.size()) { toast("ไม่ได้ยินเสียง ลองพูดใหม่นะ"); return; }
  if (nm) {   // hand the name to the hatch screen
    xSemaphoreTake(nvMux, portMAX_DELAY); u8cpy(NVs.vName, items[0]["t"] | "", sizeof NVs.vName); NVs.vNameSeq++; NVs.ver++; xSemaphoreGive(nvMux);
    return;
  }
  char m[160] = ""; int cnt = 0;
  for (JsonObject it : items) {
    const char *t = it["t"] | "", *d = ev ? (it["d"] | "") : (it["due"] | ""), *tm = it["tm"] | "";
    if (!t[0] || nOps >= 16) continue;
    String a = uid36() + "\x1f" + t + "\x1f" + d + "\x1f" + tm;
    ops[nOps].cmd = ev ? NC_EV_ADD : NC_TODO_ADD; strlcpy(ops[nOps].arg, a.c_str(), sizeof ops[nOps].arg); nOps++; syncReq = true;
    if (haveDoc) applyOne(ops[nOps - 1]);
    if (!cnt) {
      char when[40] = "";
      if (strlen(d) == 10) { char today[12], tmr[12]; localDate(today); localDate(tmr, 1);
        if (!strcmp(d, today)) strcpy(when, "วันนี้"); else if (!strcmp(d, tmr)) strcpy(when, "พรุ่งนี้"); else { int mm = atoi(d + 5); snprintf(when, sizeof when, "%d %s", atoi(d + 8), mm >= 1 && mm <= 12 ? TH_MON[mm - 1] : ""); } }
      snprintf(m, sizeof m, "%s %s%s%s%s%s", ev ? "เพิ่มนัด:" : "เพิ่มงาน:", t, when[0] ? " · " : "", when, tm[0] ? " " : "", tm);
    }
    cnt++;
  }
  if (haveDoc) buildView();
  if (cnt > 1) snprintf(m, sizeof m, "%s %d %s", ev ? "เพิ่มนัด" : "เพิ่มงาน", cnt, ev ? "นัดแล้ว" : "อย่างแล้ว");
  toast(cnt ? m : "ไม่ได้ยินเสียง ลองพูดใหม่นะ");
}

static char bootPrev[40]; static int bootReason = 0; static bool diagSent = false;
static String ascii(const char *s, int max) {   // breadcrumbs may hold leftovers from a crash: keep printable ASCII only
  String o; for (int i = 0; s[i] && i < max; i++) { char c = s[i]; o += (c >= 32 && c < 127) ? c : '?'; } return o;
}
static void sendDiag() {
  diagSent = true;
  JsonDocument d; d["u"] = aUser; d["v"] = FW_VER; d["rr"] = bootReason; d["prev"] = ascii(bootPrev, 39); d["ui"] = ascii(bcUi, 39); d["boot"] = bcBoots;
  d["heap"] = heap_caps_get_free_size(MALLOC_CAP_INTERNAL); d["hmin"] = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  d["ps"] = heap_caps_get_free_size(MALLOC_CAP_SPIRAM); d["stk"] = uxTaskGetStackHighWaterMark(nullptr); d["rssi"] = WiFi.RSSI();
  d["tok"] = aTok.length() > 0; d["sync"] = ascii(NVs.dSync, 39); d["wifi"] = WiFi.SSID(); d["rails"] = railInfo;
  String b = "{\"p\":" + jsonOf(d) + "}"; String o; rpc("tama_diag_log", b, o);
}
// ---- update over Wi-Fi (firmware published next to the installer, flash/ota.json)
static int verNum(const char *v) { int a = 0, b = 0, c = 0; sscanf(v, "%d.%d.%d", &a, &b, &c); return a * 10000 + b * 100 + c; }
static String otaBin; static uint32_t otaLastCheck = 0;
static void otaSet(int st, const char *msg) { xSemaphoreTake(nvMux, portMAX_DELAY); NVs.otaState = st; if (msg) strlcpy(NVs.otaMsg, msg, sizeof NVs.otaMsg); NVs.ver++; xSemaphoreGive(nvMux); }
static void otaCheck() {
  otaLastCheck = millis(); otaSet(1, "กำลังเช็คเวอร์ชัน…"); crumb("ota check");
  NetworkClientSecure cli; cli.setInsecure(); HTTPClient http; http.setTimeout(12000); http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  int code = -1; String out;
  if (http.begin(cli, String(OTA_BASE) + "ota.json?t=" + String(millis()))) { code = http.GET(); if (code == 200) out = http.getString(); http.end(); }
  JsonDocument d;
  if (code != 200 || deserializeJson(d, out)) { char m[48]; snprintf(m, sizeof m, "เช็คไม่ได้ (%d)", code); otaSet(4, m); return; }
  const char *v = d["version"] | "0"; otaBin = (const char *)(d["bin"] | "");
  xSemaphoreTake(nvMux, portMAX_DELAY); strlcpy(NVs.otaVer, v, sizeof NVs.otaVer); xSemaphoreGive(nvMux);
  if (verNum(v) > verNum(FW_VER) && otaBin.length()) { char m[64]; snprintf(m, sizeof m, "มีเวอร์ชันใหม่ %s", v); otaSet(2, m); }
  else otaSet(5, "เป็นเวอร์ชันล่าสุดแล้ว");
}
static void otaRun() {
  otaCheck(); if (NVs.otaState != 2) return;   // always re-read ota.json: the file it named may be gone
  otaSet(3, "กำลังดาวน์โหลด…"); crumb("ota run");
  NetworkClientSecure cli; cli.setInsecure(); cli.setTimeout(20);
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(false);
  httpUpdate.onProgress([](int cur, int total) { static int lastPct = -1; int p = total > 0 ? (int)((int64_t)cur * 100 / total) : 0; if (p != lastPct) { lastPct = p; xSemaphoreTake(nvMux, portMAX_DELAY); NVs.otaPct = p; NVs.ver++; xSemaphoreGive(nvMux); } });
  t_httpUpdate_return r = httpUpdate.update(cli, String(OTA_BASE) + otaBin);
  if (r == HTTP_UPDATE_OK) { otaSet(3, "เสร็จแล้ว กำลังรีสตาร์ท…"); otaRebootAt = millis() + 2500; return; }
  char m[64]; snprintf(m, sizeof m, "อัปเดตไม่สำเร็จ (%d) ลองใหม่อีกครั้ง", httpUpdate.getLastError()); otaSet(4, m); otaBin = "";
}


// ---- saved Wi-Fi networks (last 10, newest first), NVS "wl" = ssid \x1f pass \x1e ssid \x1f pass ...
#define NKNOWN 10
static String kSsid[NKNOWN], kPass[NKNOWN]; static int nKnown = 0;
static void knownPublish() {
  xSemaphoreTake(nvMux, portMAX_DELAY); NVs.nknown = nKnown; for (int i = 0; i < nKnown; i++) strlcpy(NVs.known[i], kSsid[i].c_str(), sizeof NVs.known[i]); NVs.ver++; xSemaphoreGive(nvMux);
}
static void knownStore() {
  String o; for (int i = 0; i < nKnown; i++) { if (i) o += '\x1e'; o += kSsid[i]; o += '\x1f'; o += kPass[i]; }
  np.putString("wl", o); knownPublish();
}
static void knownLoad() {
  String s = np.getString("wl", ""); nKnown = 0;
  // read any control-character separated list as ssid, pass, ssid, pass ... (also older layouts)
  String tok[2 * NKNOWN]; int nt = 0, st = 0;
  for (int i = 0; i <= (int)s.length() && nt < 2 * NKNOWN; i++) {
    if (i == (int)s.length() || (uint8_t)s[i] < 0x20) {
      if (i == (int)s.length() || (uint8_t)s[i] == 0x1e || (uint8_t)s[i] == 0x1f || (uint8_t)s[i] == '\n' || (uint8_t)s[i] == 0x1d) { tok[nt++] = s.substring(st, i); st = i + 1; }
    }
  }
  for (int i = 0; i + 1 < nt + 1 && nKnown < NKNOWN; i += 2) { if (!tok[i].length()) continue; kSsid[nKnown] = tok[i]; kPass[nKnown] = i + 1 < nt ? tok[i + 1] : ""; nKnown++; }
  if (wSsid.length()) {   // the current network is always known
    int j = -1; for (int i = 0; i < nKnown; i++) if (kSsid[i] == wSsid) j = i;
    if (j < 0 && nKnown < NKNOWN) { kSsid[nKnown] = wSsid; kPass[nKnown] = wPass; nKnown++; }
  }
  knownPublish();
}
static void knownRemember(const String &ss, const String &pw) {
  int j = -1; for (int i = 0; i < nKnown; i++) if (kSsid[i] == ss) j = i;
  if (j < 0) j = nKnown < NKNOWN ? nKnown++ : NKNOWN - 1;   // full: drop the oldest
  for (int i = j; i > 0; i--) { kSsid[i] = kSsid[i - 1]; kPass[i] = kPass[i - 1]; }
  kSsid[0] = ss; kPass[0] = pw; knownStore();
}
static void knownForget(const String &ss) {
  int w = 0; for (int i = 0; i < nKnown; i++) if (kSsid[i] != ss) { kSsid[w] = kSsid[i]; kPass[w] = kPass[i]; w++; }
  nKnown = w; knownStore();
}
static bool knownPass(const String &ss, String &pw) { for (int i = 0; i < nKnown; i++) if (kSsid[i] == ss) { pw = kPass[i]; return true; } return false; }
// stop the driver's own reconnect loop: a scan is refused while it is connecting
static void wifiIdle() {
  WiFi.setAutoReconnect(false);
  if (WiFi.status() != WL_CONNECTED) { esp_wifi_disconnect(); delay(150); }
}
static bool tryConnect(const String &ss, const String &pw, uint32_t ms) {
  WiFi.disconnect(false); delay(100); WiFi.begin(ss.c_str(), pw.c_str());
  uint32_t t0 = millis(); while (WiFi.status() != WL_CONNECTED && millis() - t0 < ms) delay(100);
  return WiFi.status() == WL_CONNECTED;
}
// not connected: scan, then try the saved networks that are in range, strongest first
static bool connectKnown() {
  if (!nKnown) return false;
  crumb("known scan"); wifiIdle();
  int n = WiFi.scanNetworks(false, false, false, 300);
  if (n <= 0) { WiFi.scanDelete(); if (wSsid.length()) WiFi.begin(wSsid.c_str(), wPass.c_str()); return false; }
  struct C { int k; int rssi; } c[NKNOWN]; int nc = 0;
  for (int i = 0; i < n; i++) for (int k = 0; k < nKnown; k++) if (WiFi.SSID(i) == kSsid[k]) {
    int j = 0; while (j < nc && c[j].k != k) j++;
    if (j == nc) { c[nc].k = k; c[nc].rssi = WiFi.RSSI(i); nc++; } else if (WiFi.RSSI(i) > c[j].rssi) c[j].rssi = WiFi.RSSI(i);
  }
  WiFi.scanDelete();
  for (int a = 1; a < nc; a++) for (int b = a; b > 0 && c[b].rssi > c[b - 1].rssi; b--) { C t = c[b]; c[b] = c[b - 1]; c[b - 1] = t; }
  for (int i = 0; i < nc && i < 3; i++) {
    String ss = kSsid[c[i].k], pw = kPass[c[i].k];
    if (tryConnect(ss, pw, 15000)) {
      wSsid = ss; wPass = pw; np.putString("ws", wSsid); np.putString("wp", wPass); knownRemember(ss, pw);
      xSemaphoreTake(nvMux, portMAX_DELAY); strlcpy(NVs.ssid, wSsid.c_str(), sizeof NVs.ssid); NVs.ver++; xSemaphoreGive(nvMux);
      WiFi.setAutoReconnect(true); return true;
    }
  }
  if (wSsid.length()) WiFi.begin(wSsid.c_str(), wPass.c_str());
  return false;
}

// ---- set up on the board itself (no phone): scan, connect, log in
static void doScan() {
  xSemaphoreTake(nvMux, portMAX_DELAY); NVs.scanning = 1; NVs.ver++; xSemaphoreGive(nvMux);
  wifiIdle(); WiFi.scanDelete();
  int n = -1, tries = 0;
  while (tries < 5) {
    tries++; n = WiFi.scanNetworks(false, false, false, 300);
    if (n >= 0) break;
    WiFi.scanDelete(); esp_wifi_disconnect(); delay(400 * tries);
  }
  if (n < 0) {
    char m[64]; snprintf(m, sizeof m, "ค้นหาไม่สำเร็จ (%d/%d) แตะค้นหาใหม่", n, tries); setMsg(m);
    xSemaphoreTake(nvMux, portMAX_DELAY); NVs.nap = 0; NVs.scanning = 0; NVs.ver++; xSemaphoreGive(nvMux);
    if (wSsid.length() && WiFi.status() != WL_CONNECTED) WiFi.begin(wSsid.c_str(), wPass.c_str());
    WiFi.setAutoReconnect(true); return;
  }
  NetAP tmp[16]; int k = 0;
  for (int i = 0; i < n && k < 16; i++) {
    String s = WiFi.SSID(i); if (!s.length()) continue;
    int j = 0; while (j < k && strcmp(tmp[j].ssid, s.c_str())) j++;
    if (j < k) { if (WiFi.RSSI(i) > tmp[j].rssi) tmp[j].rssi = WiFi.RSSI(i); continue; }
    strlcpy(tmp[k].ssid, s.c_str(), sizeof tmp[k].ssid); tmp[k].rssi = WiFi.RSSI(i); tmp[k].lock = WiFi.encryptionType(i) != WIFI_AUTH_OPEN; k++;
  }
  WiFi.scanDelete();
  for (int a = 1; a < k; a++) for (int c = a; c > 0 && tmp[c].rssi > tmp[c - 1].rssi; c--) { NetAP t = tmp[c]; tmp[c] = tmp[c - 1]; tmp[c - 1] = t; }
  xSemaphoreTake(nvMux, portMAX_DELAY); memcpy(NVs.ap, tmp, sizeof tmp); NVs.nap = k; NVs.scanning = 0; NVs.portalMsg[0] = 0; NVs.ver++; xSemaphoreGive(nvMux);
  if (wSsid.length() && WiFi.status() != WL_CONNECTED) WiFi.begin(wSsid.c_str(), wPass.c_str());
  WiFi.setAutoReconnect(true);
}
static void setBusy(bool b) { xSemaphoreTake(nvMux, portMAX_DELAY); NVs.setupBusy = b; NVs.ver++; xSemaphoreGive(nvMux); }
static void doWifiSet(const char *arg) {   // "ssid\x1fpassword"
  const char *sep = strchr(arg, 0x1f); String ss = sep ? String(arg).substring(0, sep - arg) : String(arg), pw = sep ? String(sep + 1) : String("");
  bool useSaved = pw == "\x01"; if (useSaved && !knownPass(ss, pw)) pw = "";
  setBusy(true); setMsg(("กำลังต่อ " + ss + "…").c_str());
  wifiIdle();
  if (!tryConnect(ss, pw, 20000)) {
    if (useSaved) { knownForget(ss); setMsg("ต่อไม่ได้ · แตะอีกครั้งเพื่อใส่รหัสใหม่"); } else setMsg("ต่อไม่ได้ ตรวจรหัสอีกครั้ง");
    setBusy(false); WiFi.setAutoReconnect(true);
    xSemaphoreTake(nvMux, portMAX_DELAY); NVs.wifi = 3; NVs.ver++; xSemaphoreGive(nvMux);
    if (wSsid.length()) { WiFi.disconnect(false); WiFi.begin(wSsid.c_str(), wPass.c_str()); }   // back to the old network
    return;
  }
  wSsid = ss; wPass = pw; np.putString("ws", wSsid); np.putString("wp", wPass); knownRemember(ss, pw); WiFi.setAutoReconnect(true);
  xSemaphoreTake(nvMux, portMAX_DELAY); NVs.wifi = 2; strlcpy(NVs.ssid, wSsid.c_str(), sizeof NVs.ssid); NVs.ver++; xSemaphoreGive(nvMux);
  configTzTime("ICT-7", "pool.ntp.org", "time.google.com");
  setMsg("ต่อ Wi-Fi สำเร็จ · จำรหัสไว้แล้ว"); setBusy(false); syncReq = true;
}
static void doLogin(const char *arg) {   // "user\x1fpin"
  const char *sep = strchr(arg, 0x1f); if (!sep) return;
  String u = String(arg).substring(0, sep - arg), pin = String(sep + 1);
  if (WiFi.status() != WL_CONNECTED) { setMsg("ต่อ Wi-Fi ก่อนนะ"); return; }
  setBusy(true); setMsg("กำลังเข้าบัญชี…");
  String tok, usr, err = loginRpc(u, pin, tok, usr);
  if (err.length()) { setMsg(err.c_str()); setBusy(false); xSemaphoreTake(nvMux, portMAX_DELAY); NVs.acct = 2; NVs.ver++; xSemaphoreGive(nvMux); return; }
  aUser = usr; aTok = tok; np.putString("au", aUser); np.putString("at", aTok); loginChanged = true; haveDoc = false;
  xSemaphoreTake(nvMux, portMAX_DELAY); NVs.acct = 1; strlcpy(NVs.user, aUser.c_str(), sizeof NVs.user); NVs.ver++; xSemaphoreGive(nvMux);
  setMsg("เข้าบัญชีสำเร็จ"); setBusy(false); syncReq = true; diagSent = false;
}
static void netTask(void *) {
  bootReason = (int)esp_reset_reason();
  if (bcMagic == 0x7A11u) { bcNet[39] = 0; bcUi[39] = 0; snprintf(bootPrev, sizeof bootPrev, "%s", bcNet); bcBoots++; } else { bootPrev[0] = 0; bcUi[0] = 0; bcBoots = 1; }
  bcMagic = 0x7A11u; crumb("start");
  NVs.dReason = bootReason; strlcpy(NVs.dPrev, bootPrev, sizeof NVs.dPrev); NVs.dBootN = bcBoots;
  np.begin("net", false);
  wSsid = np.getString("ws", ""); wPass = np.getString("wp", ""); aUser = np.getString("au", ""); aTok = np.getString("at", "");
  knownLoad();
  xSemaphoreTake(nvMux, portMAX_DELAY);
  strlcpy(NVs.ssid, wSsid.c_str(), sizeof NVs.ssid); strlcpy(NVs.user, aUser.c_str(), sizeof NVs.user);
  NVs.acct = aTok.length() ? 1 : 0; NVs.wifi = wSsid.length() ? 1 : 0; NVs.ver++;
  xSemaphoreGive(nvMux);
  if (!aTok.length()) { appsDoc.to<JsonObject>(); haveDoc = true; buildView(); }   // no account: same empty apps as the web
  WiFi.mode(WIFI_STA); WiFi.setSleep(true);
  if (wSsid.length()) WiFi.begin(wSsid.c_str(), wPass.c_str());
  bool timeSet = false; uint32_t lastTry = millis(); bool wasConn = false;
  for (;;) {
    NetCmd c;
    while (xQueueReceive(netQ, &c, 0) == pdTRUE) {
      if (c.cmd == NC_PORTAL) portalStart();
      else if (c.cmd == NC_PORTAL_STOP) portalStop();
      else if (c.cmd == NC_SYNC) syncReq = true;
      else if (c.cmd == NC_SCAN) doScan();
      else if (c.cmd == NC_WIFI_SET) doWifiSet(c.arg);
      else if (c.cmd == NC_LOGIN) doLogin(c.arg);
      else if (c.cmd == NC_OTA_CHECK) { if (WiFi.status() == WL_CONNECTED) otaCheck(); else otaSet(4, "ต่อ Wi-Fi ก่อนนะ"); }
      else if (c.cmd == NC_OTA_RUN) { if (WiFi.status() == WL_CONNECTED) otaRun(); else otaSet(4, "ต่อ Wi-Fi ก่อนนะ"); }
      else if (c.cmd == NC_LOGOUT) { aTok = ""; np.remove("at"); haveDoc = false; xSemaphoreTake(nvMux, portMAX_DELAY); NVs.acct = 0; NVs.ntodo = NVs.nev = 0; NVs.ver++; xSemaphoreGive(nvMux); }
      else if (c.cmd == NC_FRIENDS) { if (WiFi.status() == WL_CONNECTED) loadFriends(); }
      else if (c.cmd == NC_LIKE) { if (WiFi.status() == WL_CONNECTED && aTok.length()) { String o; rpc("tama_like", "{" + authBody() + ",\"p_to\":" + jstr(c.arg) + "}", o); } }
      else if (c.cmd == NC_WT_CONTACTS) { if (WiFi.status() == WL_CONNECTED && aTok.length()) loadContacts(); }
      else if (c.cmd == NC_WT_THREAD) { if (WiFi.status() == WL_CONNECTED && aTok.length()) loadThread(c.arg); }
      else if (c.cmd == NC_WT_PLAY) { if (WiFi.status() == WL_CONNECTED && aTok.length()) playMsg(atol(c.arg)); }
      else if (c.cmd == NC_VOICE_ADD) { if (WiFi.status() == WL_CONNECTED && aTok.length()) voiceAdd(c.arg); else { vBusySet(0); toast("ยังไม่ได้ต่อเน็ต"); } }
      else if (c.cmd == NC_WT_SEND) { if (WiFi.status() == WL_CONNECTED && aTok.length()) sendRec(c.arg); else toast("ยังไม่ได้ต่อเน็ต"); }
      else if (NC_IS_OP(c.cmd) && nOps < 16) {
        ops[nOps].cmd = c.cmd; strlcpy(ops[nOps].arg, c.arg, sizeof ops[nOps].arg); nOps++; syncReq = true;
        if (haveDoc) { applyOne(ops[nOps - 1]); buildView(); }   // show it now; re-applied on the fresh server copy at sync
      }
    }
    if (web) { dns->processNextRequest(); web->handleClient(); if (pendSave) doPendingSave(); if (portalStopAt && millis() > portalStopAt) { portalStopAt = 0; portalStop(); } }
    // radio nap: screen off for 2 min -> Wi-Fi off; wake it every 5 min to sync / check messages (off again when done), and at once when the screen turns on
    static bool napping = false; static uint32_t offSince = 0, napAt = 0, upAt = 0;
    if (ptScreenOn || web) offSince = millis();
    if (napping && (ptScreenOn || web || millis() - napAt > 300000UL)) {
      napping = false; netNapping = false; upAt = millis(); WiFi.mode(WIFI_STA); WiFi.setSleep(true);
      if (wSsid.length()) WiFi.begin(wSsid.c_str(), wPass.c_str());
      lastTry = millis(); syncReq = true; lastInbox = 0;
    }
    if (!napping && !ptScreenOn && !web && wSsid.length() && millis() - offSince > 120000UL && millis() - upAt > 12000UL &&
        ((!petOut && !syncReq && lastInbox && (int32_t)(lastInbox - upAt) >= 0 && WiFi.status() == WL_CONNECTED) || millis() - upAt > 60000UL) && NVs.otaState != 3) {
      napping = true; netNapping = true; napAt = millis(); WiFi.disconnect(true); WiFi.mode(WIFI_OFF);
    }
    if (ptWoke) { ptWoke = false; if (millis() - lastSync > 60000) syncReq = true; lastInbox = 0; }   // screen just woke: fresh data now
    bool conn = !napping && WiFi.status() == WL_CONNECTED;
    if (conn != wasConn) {
      wasConn = conn;
      xSemaphoreTake(nvMux, portMAX_DELAY); NVs.wifi = conn ? 2 : (wSsid.length() ? 1 : 0); NVs.ver++; xSemaphoreGive(nvMux);
      if (conn) { configTzTime("ICT-7", "pool.ntp.org", "time.google.com"); syncReq = true; }
    }
    // not connected: every 30 s look for any saved network (every 2 min after several misses)
    static int missN = 0;
    if (conn) missN = 0;
    if (!conn && !napping && nKnown && !web && millis() - lastTry > (missN < 6 ? 30000UL : 120000UL)) { lastTry = millis(); if (!connectKnown()) missN++; else missN = 0; }
    if (conn && !timeSet && time(nullptr) > 1700000000) { timeSet = true; ntpLocal = time(nullptr) + 7 * 3600; }
    if (conn && timeSet && millis() % 3600000 < 60) timeSet = false;   // re-read NTP about hourly
    if (conn && !diagSent && millis() > 8000) sendDiag();
    if (conn && timeSet && (!otaLastCheck ? millis() > 20000 : millis() - otaLastCheck > 6UL * 3600000UL) && NVs.otaState != 3) otaCheck();   // look for a new version at start and every 6 h
    if (conn) battSend();
    if (conn && aTok.length() && (syncReq || millis() - lastSync > (ptScreenOn ? 300000UL : 900000UL))) { syncReq = false; lastSync = millis(); doSync(); }
    if (conn && aTok.length() && millis() - lastInbox > (ptScreenOn ? 15000u : 90000u)) pollInbox();   // walkie: every 15 s, every 90 s with the screen off
    if (conn && aTok.length() && ptScreenOn && millis() - lastContacts > 120000) loadContacts();
    if (playClearAt && millis() > playClearAt) { playClearAt = 0; NVs.playId = 0; publish(); }
    if (conn && aTok.length() && petOut) {
      xSemaphoreTake(nvMux, portMAX_DELAY); String *o = petOut; petOut = nullptr; xSemaphoreGive(nvMux);
      String body = "{\"p_user\":" + jstr(aUser) + ",\"p_token\":" + jstr(aTok) + "," + *o + "}", r;
      int sc = rpc("tama_save", body, r); delete o;
      // the server refuses to replace a living pet with a different one (another device hatched it): adopt the server's pet
      if (sc == 200) { JsonDocument q; if (!deserializeJson(q, r) && !(q["ok"] | true) && !strcmp(q["err"] | "", "other_pet") && q["save"].is<JsonObject>()) {
        String *in = new String("{\"ok\":true,\"save\":" + jsonOf(q["save"]) + "}");
        adoptReq = true; xSemaphoreTake(nvMux, portMAX_DELAY); delete petIn; petIn = in; xSemaphoreGive(nvMux);
      } }
    }
    static uint32_t lastStat = 0; if (millis() - lastStat > 3000) { lastStat = millis(); xSemaphoreTake(nvMux, portMAX_DELAY); diagStat(); NVs.ver++; xSemaphoreGive(nvMux); crumb("idle"); }
    vTaskDelay(pdMS_TO_TICKS(web ? 5 : ptScreenOn ? 50 : napping ? 500 : 200));
  }
}
static void netInit() {
  nvMux = xSemaphoreCreateMutex();
  netQ = xQueueCreate(16, sizeof(NetCmd));
  xTaskCreatePinnedToCore(netTask, "net", 24576, nullptr, 1, nullptr, 0);
}
