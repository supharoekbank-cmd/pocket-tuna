// Pet sync with the web account (same save object the Safari version uses).
#pragma once
static const char *ITEM_IDS[34] = {"rice", "fish", "milk", "apple", "egg", "chicken", "icecream", "sushi", "cake",
  "ball", "yarn", "duck", "beach", "car", "teddy", "kite", "robot",
  "bath", "hands", "teeth", "potty", "comb", "nails", "spa",
  "pill", "thermo", "plaster", "vitamin", "honey",
  "sleep", "nap", "lullaby", "blanket", "pillow"};
static const char *STN[13] = {"happy", "hungry", "sleep", "sick", "sad", "dirty", "tired", "angry", "sulk", "sorrow", "cry", "coax", "dead"};
static JsonDocument cloudPet; static bool cloudHave = false, cloudDirty = false; static uint32_t lastPush = 0, lastPeriodic = 0;

// a new pet starts (death or reset): like the web, keep coins/stars/items/book/daily, log the old pet in hist, default outfits
static void cloudStartNew(const char *cause) {
  if (!cloudHave) return;
  JsonDocument nd; JsonObject o = cloudPet.as<JsonObject>();
  for (const char *k : {"coins", "stars", "inv", "book", "daily"}) if (!o[k].isNull()) nd[k] = o[k];
  static const char *SK[5] = {"baby", "child", "teen", "adult", "elder"};
  JsonArray h = nd["hist"].to<JsonArray>();
  JsonObject e = h.add<JsonObject>();
  e["n"] = P.name; e["sp"] = P.species; e["born"] = (uint64_t)P.born * 1000ULL; e["died"] = (uint64_t)(P.dead ? P.deadTs : pt_now()) * 1000ULL; e["cause"] = cause; e["stage"] = P.stage < 5 ? P.stage : 4;
  int k = 0; for (JsonVariant x : o["hist"].as<JsonArray>()) { if (++k > 30) break; h.add(x); }
  JsonObject w = nd["wear"].to<JsonObject>();
  for (int i = 0; i < 5; i++) w[SK[i]].to<JsonObject>();
  w["baby"]["a"] = "ab1"; w["teen"]["h"] = "ht1"; w["adult"]["a"] = "aa1"; w["elder"]["a"] = "ae1";
  cloudPet.set(nd);
}
static void cloudToP(JsonObject s) {
  strlcpy(P.name, s["name"] | P.name, sizeof P.name);
  strlcpy(P.species, s["species"] | "bear", sizeof P.species);
  P.born = (uint32_t)((uint64_t)(s["born"] | (double)P.born * 1000) / 1000);
  P.ts = (uint32_t)((uint64_t)(s["ts"] | (double)pt_now() * 1000) / 1000);
  P.food = s["food"] | 80.0; P.fun = s["fun"] | 80.0; P.energy = s["energy"] | 80.0; P.clean = s["clean"] | 80.0;
  P.sleeping = s["sleeping"] | false; P.sick = s["sick"] | false; P.stage = s["stage"] | 0; P.lifespan = s["lifespan"] | 30;
  P.neglect = s["neglect"] | 0.0; P.starveH = s["starveH"] | 0.0; P.sickH = s["sickH"] | 0.0; P.critH = s["critH"] | 0.0; P.pillow = s["pillow"] | 0.0;
  P.napUntil = (uint32_t)((uint64_t)(s["napUntil"] | 0.0) / 1000); P.vitUntil = (uint32_t)((uint64_t)(s["vitUntil"] | 0.0) / 1000); P.sulkUntil = (uint32_t)((uint64_t)(s["sulkUntil"] | 0.0) / 1000);
  P.dead = 0;
  if (s["dead"].is<JsonObject>()) {
    P.dead = 1; P.deadTs = (uint32_t)((uint64_t)(s["dead"]["ts"] | 0.0) / 1000); P.deadCause = 0;
    const char *c = s["dead"]["cause"] | ""; for (int i = 0; i < 4; i++) if (!strcmp(c, DEATH[i])) P.deadCause = i;
  }
  P.stars = s["stars"] | 0;
  P.inv = 0;
  JsonObject it = s["inv"]["it"];
  for (int i = 0; i < 34; i++) if (it[ITEM_IDS[i]] | 0) P.inv |= (uint64_t)1 << i;
  P.cntFeed = s["cnt"]["feed"] | 0; P.cntPlay = s["cnt"]["play"] | 0; P.cntBath = s["cnt"]["bath"] | 0; P.cntMed = s["cnt"]["med"] | 0;
  P.easy = !strcmp(s["diff"] | "", "easy");
  strlcpy(P.form, s["form"] | "", sizeof P.form);
  static const char *SK[5] = {"baby", "child", "teen", "adult", "elder"};
  static const char *SL[3] = {"s", "a", "h"};
  memset(P.wear, 0, sizeof P.wear);
  for (int k = 0; k < 5; k++) for (int l = 0; l < 3; l++) strlcpy(P.wear[k][l], s["wear"][SK[k]][SL[l]] | "", sizeof P.wear[k][l]);
  if (P.stage > 4) P.stage = 4;
}
static void PToCloud(JsonObject s) {
  s["v"] = 2; s["name"] = P.name; s["species"] = P.species;
  s["born"] = (uint64_t)P.born * 1000ULL; s["ts"] = (uint64_t)P.ts * 1000ULL;
  s["food"] = P.food; s["fun"] = P.fun; s["energy"] = P.energy; s["clean"] = P.clean;
  s["sleeping"] = (bool)P.sleeping; s["sick"] = (bool)P.sick; s["stage"] = P.stage; s["lifespan"] = P.lifespan;
  s["neglect"] = P.neglect; s["starveH"] = P.starveH; s["sickH"] = P.sickH; s["critH"] = P.critH; s["pillow"] = P.pillow;
  s["napUntil"] = (uint64_t)P.napUntil * 1000ULL; s["vitUntil"] = (uint64_t)P.vitUntil * 1000ULL; s["sulkUntil"] = (uint64_t)P.sulkUntil * 1000ULL;
  if (P.dead) { s["dead"].to<JsonObject>(); s["dead"]["ts"] = (uint64_t)P.deadTs * 1000ULL; s["dead"]["cause"] = DEATH[P.deadCause]; } else s["dead"] = nullptr;
  s["stars"] = P.stars;
  if (!s["inv"].is<JsonObject>()) s["inv"].to<JsonObject>();
  if (!s["inv"]["it"].is<JsonObject>()) s["inv"]["it"].to<JsonObject>();
  for (int i = 0; i < 34; i++) if (P.inv >> i & 1) s["inv"]["it"][ITEM_IDS[i]] = 1;
  if (!s["cnt"].is<JsonObject>()) s["cnt"].to<JsonObject>();
  s["cnt"]["feed"] = P.cntFeed; s["cnt"]["play"] = P.cntPlay; s["cnt"]["bath"] = P.cntBath; s["cnt"]["med"] = P.cntMed;
  if (!s["diff"].is<const char *>()) s["diff"] = "normal";
}
static int r10(float v) { return ((int)(v + 5) / 10) * 10; }
static void petCloudTick() {
  if (loginChanged) { loginChanged = false; cloudHave = false; P.cloudTs = 0; coinBal = -1; coinDirty = false; wOwn = wBought = 0; }
  if (NV.acct != 1 && coinBal >= 0 && !cloudHave) coinBal = -1;
  if (adoptReq) { adoptReq = false; P.cloudTs = 0; }
  String *in = nullptr;
  if (nvMux) { xSemaphoreTake(nvMux, portMAX_DELAY); in = petIn; petIn = nullptr; xSemaphoreGive(nvMux); }
  if (in) {
    JsonDocument r;
    if (!deserializeJson(r, *in) && (r["ok"] | false)) {
      JsonObject sv = r["save"];
      cloudHave = true; cloudHaveDbg = 1; cloudTsDbg = sv.isNull() ? 0 : (uint64_t)(sv["ts"] | 0.0);
      if (!sv.isNull() && strlen(sv["name"] | "")) {
        cloudPet.set(sv);
        if (!coinDirty) coinBal = sv["coins"] | 0;
        wOwn = 0; for (JsonPair kv : sv["inv"]["w"].as<JsonObject>()) { int wi = widIdx(kv.key().c_str()); if (wi >= 0 && (kv.value() | 0)) wOwn |= (uint64_t)1 << wi; }
        uint64_t ts = sv["ts"] | 0.0;
        if (ts > P.cloudTs + 1500) {
          bool first = P.cloudTs == 0;
          cloudToP(sv); P.cloudTs = ts; decay(); placePet(); pt_save(&P, sizeof(P));
          if (first) { char b[80]; snprintf(b, sizeof b, "โหลด %s จากบัญชีแล้ว", P.name); toast(b); }
        } else cloudDirty = true;
      } else { cloudPet.to<JsonObject>(); cloudDirty = true; if (!coinDirty) coinBal = 0; }
    }
    delete in;
  }
  if (NV.acct == 1 && cloudHave) {
    if (millis() - lastPeriodic > 300000) { lastPeriodic = millis(); cloudDirty = true; }
    if ((coinDirty || wBought || wearDirty) && millis() - lastPush > 5000) cloudDirty = true;
    if (cloudDirty && millis() - lastPush > ((coinDirty || wBought || wearDirty) ? 5000UL : 30000UL)) {
      cloudDirty = false; lastPush = millis();
      decay();
      JsonObject s = cloudPet.as<JsonObject>(); if (s.isNull()) s = cloudPet.to<JsonObject>();
      PToCloud(s); P.cloudTs = (uint64_t)P.ts * 1000ULL;
      if (coinDirty && coinBal >= 0) { s["coins"] = coinBal; coinDirty = false; }
      if (wBought) { if (!s["inv"]["w"].is<JsonObject>()) s["inv"]["w"].to<JsonObject>(); for (int i = 0; i < NWID; i++) if (wBought >> i & 1) s["inv"]["w"][WID[i]] = 1; wOwn |= wBought; wBought = 0; }
      { static const char *SK[5] = {"baby", "child", "teen", "adult", "elder"}; static const char *SL[3] = {"s", "a", "h"};
        if (!s["wear"].is<JsonObject>()) s["wear"].to<JsonObject>();
        for (int k = 0; k < 5; k++) { JsonObject w = s["wear"][SK[k]].is<JsonObject>() ? s["wear"][SK[k]].as<JsonObject>() : s["wear"][SK[k]].to<JsonObject>();
          for (int l = 0; l < 3; l++) { if (P.wear[k][l][0]) w[SL[l]] = P.wear[k][l]; else w.remove(SL[l]); } }
        wearDirty = 0; }
      JsonDocument sum;
      sum["n"] = P.name; sum["sp"] = P.species; sum["born"] = (uint64_t)P.born * 1000ULL; sum["st"] = P.stage;
      { int k = P.stage < 5 ? P.stage : 4; static const char *BGK[5] = {"rpg", "living", "bathp", "cozy", "cabin"};
        sum["s"] = P.wear[k][0]; sum["a"] = P.wear[k][1]; sum["h"] = P.wear[k][2]; sum["form"] = P.form; sum["bg"] = BGK[P.scene < 5 ? P.scene : 0]; }
      sum["mood"] = STN[petState()];
      sum["dead"] = (bool)P.dead; sum["died"] = P.dead ? (uint64_t)P.deadTs * 1000ULL : 0;
      sum["food"] = r10(P.food); sum["fun"] = r10(P.fun); sum["energy"] = r10(P.energy); sum["clean"] = r10(P.clean);
      String *o = new String("\"p_save\":" + jsonOf(cloudPet) + ",\"p_summary\":" + jsonOf(sum));
      xSemaphoreTake(nvMux, portMAX_DELAY); delete petOut; petOut = o; xSemaphoreGive(nvMux);
    }
  }
}
