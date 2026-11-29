// @ts-nocheck
import { createClient } from "jsr:@supabase/supabase-js@2";
// Pocket Tuna: read-only calendar. Fetches the account's .ics links (Google / Apple / any),
// expands the next 15 days into Thai local date/time and caches the result for 15 minutes.
// Minimal iCalendar (.ics) reader for Pocket Tuna: expands events into a window and returns
// local (Asia/Bangkok) date/time strings. Plain JS so it runs in Node (tests) and Deno (edge function).
const OUT_TZ = 'Asia/Bangkok';

function unfold(text) {
  return text.replace(/\r\n/g, '\n').replace(/\r/g, '\n').replace(/\n[ \t]/g, '').split('\n');
}
function unesc(v) { return v.replace(/\\n/gi, ' ').replace(/\\([,;\\])/g, '$1').trim(); }
function parseLine(line) {
  const c = line.indexOf(':'); if (c < 0) return null;
  const head = line.slice(0, c), value = line.slice(c + 1);
  const parts = head.split(';'); const name = parts[0].toUpperCase(); const params = {};
  for (const p of parts.slice(1)) { const e = p.indexOf('='); if (e > 0) params[p.slice(0, e).toUpperCase()] = p.slice(e + 1).replace(/^"|"$/g, ''); }
  return { name, params, value };
}
// offset (ms) of a time zone at a UTC instant
function tzOffset(tz, utcMs) {
  try {
    const f = new Intl.DateTimeFormat('en-US', { timeZone: tz, hourCycle: 'h23', year: 'numeric', month: '2-digit', day: '2-digit', hour: '2-digit', minute: '2-digit', second: '2-digit' });
    const p = {}; for (const x of f.formatToParts(new Date(utcMs))) p[x.type] = x.value;
    return Date.UTC(+p.year, +p.month - 1, +p.day, +p.hour, +p.minute, +p.second) - utcMs;
  } catch (e) { return 7 * 3600e3; }
}
const WIN_TZ = { 'SE Asia Standard Time': 'Asia/Bangkok', 'Pacific Standard Time': 'America/Los_Angeles', 'Eastern Standard Time': 'America/New_York', 'GMT Standard Time': 'Europe/London', 'Tokyo Standard Time': 'Asia/Tokyo', 'Singapore Standard Time': 'Asia/Singapore', 'China Standard Time': 'Asia/Shanghai', 'UTC': 'UTC' };
function zonedToUtc(y, mo, d, h, mi, s, tz) {
  tz = WIN_TZ[tz] || tz || OUT_TZ;
  const guess = Date.UTC(y, mo - 1, d, h, mi, s);
  let off = tzOffset(tz, guess); let utc = guess - off;
  const off2 = tzOffset(tz, utc); if (off2 !== off) utc = guess - off2;
  return utc;
}
// returns {ms, allDay}
function parseDT(p) {
  if (!p) return null;
  const v = p.value.trim();
  let m = v.match(/^(\d{4})(\d{2})(\d{2})$/);
  if (m || (p.params.VALUE || '').toUpperCase() === 'DATE') { m = m || v.match(/^(\d{4})(\d{2})(\d{2})/); if (!m) return null; return { ms: Date.UTC(+m[1], +m[2] - 1, +m[3]), allDay: true }; }
  m = v.match(/^(\d{4})(\d{2})(\d{2})T(\d{2})(\d{2})(\d{2})?(Z)?$/); if (!m) return null;
  const [y, mo, d, h, mi, s] = [+m[1], +m[2], +m[3], +m[4], +m[5], +(m[6] || 0)];
  if (m[7]) return { ms: Date.UTC(y, mo - 1, d, h, mi, s), allDay: false, tz: 'UTC' };
  const tz = WIN_TZ[p.params.TZID] || p.params.TZID || OUT_TZ;
  return { ms: zonedToUtc(y, mo, d, h, mi, s, tz), allDay: false, tz };
}
function localParts(ms, allDay) {
  const t = allDay ? ms : ms + tzOffset(OUT_TZ, ms); const d = new Date(t);
  const pad = n => String(n).padStart(2, '0');
  return { d: d.getUTCFullYear() + '-' + pad(d.getUTCMonth() + 1) + '-' + pad(d.getUTCDate()), tm: allDay ? '' : pad(d.getUTCHours()) + ':' + pad(d.getUTCMinutes()) };
}
const DAYS = { SU: 0, MO: 1, TU: 2, WE: 3, TH: 4, FR: 5, SA: 6 };
function parseRule(v) { const r = {}; for (const kv of v.split(';')) { const e = kv.indexOf('='); if (e > 0) r[kv.slice(0, e).toUpperCase()] = kv.slice(e + 1); } return r; }
// expand a master event; start = {ms, allDay}
function expand(start, rule, exdates, from, to, maxN) {
  const out = [];
  if (!rule) { out.push(start.ms); return out; }
  const R = parseRule(rule); const freq = (R.FREQ || '').toUpperCase(); const iv = Math.max(1, +R.INTERVAL || 1);
  const count = R.COUNT ? +R.COUNT : Infinity;
  let until = Infinity; if (R.UNTIL) { const u = parseDT({ value: R.UNTIL, params: {} }); if (u) until = u.allDay ? u.ms + 86400e3 - 1 : u.ms; }
  // iterate in the event's own wall clock (its TZID), so weekdays/DST follow the calendar it came from
  const tz = start.allDay ? 'UTC' : (start.tz || OUT_TZ);
  const off = start.allDay ? 0 : tzOffset(tz, start.ms); const base = new Date(start.ms + off);
  const hh = base.getUTCHours(), mm = base.getUTCMinutes();
  const byday = (R.BYDAY || '').split(',').map(x => x.trim().toUpperCase()).filter(Boolean);
  const bymd = (R.BYMONTHDAY || '').split(',').filter(Boolean).map(Number);
  let n = 0;
  const emit = (y, mo, d) => {
    const ms = start.allDay ? Date.UTC(y, mo, d) : zonedToUtc(y, mo + 1, d, hh, mm, 0, tz);
    if (ms < start.ms) return true;
    if (ms > until || n >= count) return false;
    n++;
    if (ms >= from && ms <= to && !exdates.has(ms)) out.push(ms);
    return ms <= to && out.length < maxN;
  };
  const y0 = base.getUTCFullYear(), m0 = base.getUTCMonth(), d0 = base.getUTCDate();
  for (let i = 0; i < 4000; i++) {
    let go = true;
    if (freq === 'DAILY') { const t = new Date(Date.UTC(y0, m0, d0 + i * iv)); go = emit(t.getUTCFullYear(), t.getUTCMonth(), t.getUTCDate()); }
    else if (freq === 'WEEKLY') {
      const wk = new Date(Date.UTC(y0, m0, d0 + i * 7 * iv - base.getUTCDay()));   // Sunday of that week
      const days = byday.length ? byday.map(b => DAYS[b.slice(-2)]).filter(x => x != null).sort((a, b) => a - b) : [base.getUTCDay()];
      for (const wd of days) { const t = new Date(wk.getTime() + wd * 86400e3); if (!(go = emit(t.getUTCFullYear(), t.getUTCMonth(), t.getUTCDate()))) break; }
    } else if (freq === 'MONTHLY') {
      const mt = new Date(Date.UTC(y0, m0 + i * iv, 1)); const Y = mt.getUTCFullYear(), M = mt.getUTCMonth();
      const dim = new Date(Date.UTC(Y, M + 1, 0)).getUTCDate();
      let ds = bymd.length ? bymd.map(x => x < 0 ? dim + 1 + x : x) : [];
      if (!ds.length && byday.length) {   // e.g. 2MO, -1FR
        for (const b of byday) { const mm2 = b.match(/^([+-]?\d+)?(SU|MO|TU|WE|TH|FR|SA)$/); if (!mm2) continue; const wd = DAYS[mm2[2]], ord = mm2[1] ? +mm2[1] : 0;
          const all = []; for (let d = 1; d <= dim; d++) if (new Date(Date.UTC(Y, M, d)).getUTCDay() === wd) all.push(d);
          if (!ord) ds.push(...all); else { const k = ord > 0 ? all[ord - 1] : all[all.length + ord]; if (k) ds.push(k); } }
      }
      if (!ds.length) ds = [d0];
      for (const d of ds.sort((a, b) => a - b)) { if (d < 1 || d > dim) continue; if (!(go = emit(Y, M, d))) break; }
    } else if (freq === 'YEARLY') { const Y = y0 + i * iv; if (new Date(Date.UTC(Y, m0, d0)).getUTCMonth() === m0) go = emit(Y, m0, d0); }
    else { out.push(start.ms); break; }
    if (!go) break;
  }
  return out;
}
function parseICS(text, from, to, maxN = 80) {
  const lines = unfold(text); const evs = []; let cur = null;
  for (const raw of lines) {
    if (/^BEGIN:VEVENT/i.test(raw)) { cur = { ex: [] }; continue; }
    if (/^END:VEVENT/i.test(raw)) { if (cur) evs.push(cur); cur = null; continue; }
    if (!cur) continue;
    const p = parseLine(raw); if (!p) continue;
    if (p.name === 'SUMMARY') cur.sum = unesc(p.value);
    else if (p.name === 'DTSTART') cur.start = parseDT(p);
    else if (p.name === 'DTEND') cur.end = parseDT(p);
    else if (p.name === 'RRULE') cur.rrule = p.value;
    else if (p.name === 'EXDATE') for (const v of p.value.split(',')) { const d = parseDT({ value: v, params: p.params }); if (d) cur.ex.push(d.ms); }
    else if (p.name === 'RECURRENCE-ID') cur.rid = parseDT(p);
    else if (p.name === 'UID') cur.uid = p.value;
    else if (p.name === 'STATUS') cur.status = p.value.toUpperCase();
  }
  const overridden = new Set(evs.filter(e => e.rid && e.uid).map(e => e.uid + '|' + e.rid.ms));
  const res = [];
  for (const e of evs) {
    if (!e.start || e.status === 'CANCELLED') continue;
    const ex = new Set(e.ex);
    if (!e.rid && e.uid) for (const k of overridden) if (k.startsWith(e.uid + '|')) ex.add(+k.split('|')[1]);
    const dur = e.end ? Math.max(0, e.end.ms - e.start.ms) : (e.start.allDay ? 86400e3 : 0);
    const lo = from - (e.start.allDay ? Math.max(dur, 86400e3) : 0);
    for (const ms of expand(e.start, e.rid ? null : e.rrule, ex, lo, to, maxN)) {
      if (e.start.allDay) {   // all-day (may span several days): one entry per day in the window, max 7
        const days = Math.max(1, Math.min(7, Math.round(dur / 86400e3) || 1));
        for (let k = 0; k < days; k++) { const dm = ms + k * 86400e3; if (dm + 86400e3 <= from - tzOffset(OUT_TZ, from) || dm > to) continue; res.push({ t: (e.sum || '(ไม่มีชื่อ)').slice(0, 60), ...localParts(dm, true), s: dm - tzOffset(OUT_TZ, dm) }); }
      } else {
        if (ms + Math.max(dur, 60e3) < from || ms > to) continue;
        res.push({ t: (e.sum || '(ไม่มีชื่อ)').slice(0, 60), ...localParts(ms, false), s: ms });
      }
    }
  }
  res.sort((a, b) => a.s - b.s || (a.tm ? 1 : 0) - (b.tm ? 1 : 0));
  const seen = new Set(); const uniq = [];
  for (const r of res) { const k = r.d + r.tm + r.t; if (seen.has(k)) continue; seen.add(k); uniq.push({ t: r.t, d: r.d, tm: r.tm }); if (uniq.length >= maxN) break; }
  return uniq;
}

const CORS = { "Access-Control-Allow-Origin": "*", "Access-Control-Allow-Headers": "content-type, apikey, authorization", "Access-Control-Allow-Methods": "POST, OPTIONS" };
const J = (o: unknown, st = 200) => new Response(JSON.stringify(o), { status: st, headers: { ...CORS, "Content-Type": "application/json" } });
async function getText(url: string) {
  const u = url.trim().replace(/^webcal:\/\//i, "https://");
  if (!/^https:\/\//i.test(u)) throw new Error("bad url");
  const r = await fetch(u, { signal: AbortSignal.timeout(12000), headers: { "User-Agent": "PocketTuna/1.0" } });
  if (!r.ok) throw new Error("http " + r.status);
  const t = await r.text();
  if (t.length > 4_000_000) throw new Error("too big");
  if (!/BEGIN:VCALENDAR/i.test(t)) throw new Error("not a calendar");
  return t;
}
Deno.serve(async (req) => {
  if (req.method === "OPTIONS") return new Response("ok", { headers: CORS });
  let b: any = {}; try { b = await req.json(); } catch (_) { return J({ ok: false, err: "bad" }, 400); }
  const sb = createClient(Deno.env.get("SUPABASE_URL")!, Deno.env.get("SUPABASE_SERVICE_ROLE_KEY")!);
  const { data: me } = await sb.rpc("tama_auth", { p_user: String(b.user || ""), p_token: String(b.token || "") });
  if (!me) return J({ ok: false, err: "auth" });
  const { data: row } = await sb.from("tama_accounts").select("cal, cal_cache, cal_at").eq("username", me).single();
  const urls: string[] = Array.isArray(row?.cal) ? row.cal : [];
  if (!urls.length) return J({ ok: true, ev: [], none: true });
  const fresh = row?.cal_at && Date.now() - new Date(row.cal_at).getTime() < 15 * 60e3;
  if (fresh && row?.cal_cache && !b.force) return J({ ok: true, ev: row.cal_cache.ev || [], err: row.cal_cache.err || "", at: row.cal_at, cached: true });
  const now = Date.now(); const bkk = new Date(now + 7 * 3600e3);
  const from = Date.UTC(bkk.getUTCFullYear(), bkk.getUTCMonth(), bkk.getUTCDate()) - 7 * 3600e3, to = from + 15 * 86400e3;
  let ev: any[] = []; const errs: string[] = []; let okN = 0;
  for (const u of urls.slice(0, 3)) {
    try { ev = ev.concat(parseICS(await getText(u), from, to, 80)); okN++; } catch (e) { errs.push(String((e as Error).message || e)); }
  }
  if (!okN && row?.cal_cache?.ev?.length) ev = row.cal_cache.ev;   // keep the last good list if every link failed
  ev.sort((a, c) => (a.d + (a.tm || "00:00")).localeCompare(c.d + (c.tm || "00:00")));
  ev = ev.slice(0, 80);
  const err = okN ? "" : errs.join("; ").slice(0, 120);
  const at = new Date().toISOString();
  await sb.from("tama_accounts").update({ cal_cache: { ev, err }, cal_at: at }).eq("username", me);
  return J({ ok: true, ev, err, at });
});
