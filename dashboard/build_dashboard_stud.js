// ============================================================
//  dashboard/build_dashboard_stud.js
//  DayDial NETPIE2020 Dashboard — Roblox Stud UI Edition
//
//  รันด้วย Node.js เพื่อสร้างไฟล์ Import สำหรับ NETPIE2020 และหน้าพรีวิว:
//    node dashboard/build_dashboard_stud.js
//
//  ผลลัพธ์:
//    - dashboard/netpie-dashboard-stud.json  (นำเข้าใน NETPIE2020 → ⋯ → Import)
//    - dashboard/preview-stud.html           (เปิดดูตัวอย่างในเบราว์เซอร์ได้ทันที)
// ============================================================

const fs = require("fs");
const path = require("path");

const D = '#["daydial-gw1"]';
const S = D + '["shadow"]';

// ── Inline SVG Stud Tile Patterns (URL-encoded, zero external image deps) ──
const STUD_TILE_LIGHT =
  "data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='20' height='20' viewBox='0 0 20 20'%3E" +
  "%3Crect x='2.5' y='2.5' width='15' height='15' rx='2.5' fill='rgba(255,255,255,0.06)'/%3E" +
  "%3Cpath d='M3.5 16.5V3.5H16.5' fill='none' stroke='rgba(255,255,255,0.34)' stroke-width='1.5'/%3E" +
  "%3Cpath d='M16.5 3.5V16.5H3.5' fill='none' stroke='rgba(0,0,0,0.28)' stroke-width='1.5'/%3E" +
  "%3Crect x='6.5' y='6.5' width='7' height='7' rx='1.5' fill='rgba(255,255,255,0.09)'/%3E" +
  "%3C/svg%3E";

const STUD_TILE_DARK =
  "data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='22' height='22' viewBox='0 0 22 22'%3E" +
  "%3Crect x='2.5' y='2.5' width='17' height='17' rx='2.5' fill='rgba(255,255,255,0.018)'/%3E" +
  "%3Cpath d='M3.5 18.5V3.5H18.5' fill='none' stroke='rgba(255,255,255,0.055)' stroke-width='1.2'/%3E" +
  "%3Cpath d='M18.5 3.5V18.5H3.5' fill='none' stroke='rgba(0,0,0,0.45)' stroke-width='1.2'/%3E" +
  "%3C/svg%3E";

const STUD_TILE_BG =
  "data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='28' height='28' viewBox='0 0 28 28'%3E" +
  "%3Crect x='3' y='3' width='22' height='22' rx='3' fill='rgba(255,255,255,0.015)'/%3E" +
  "%3Cpath d='M4 24V4H24' fill='none' stroke='rgba(120,175,255,0.065)' stroke-width='1.3'/%3E" +
  "%3Cpath d='M24 4V24H4' fill='none' stroke='rgba(0,0,0,0.42)' stroke-width='1.3'/%3E" +
  "%3C/svg%3E";

// ── Shared Roblox Stud CSS (injected once via first HTML widget) ──
const SHARED_CSS = `
@import url("https://fonts.googleapis.com/css2?family=Kanit:wght@600;700;800;900&display=swap");

/* Canvas & Freeboard pane overrides for clean dark Roblox Baseplate look */
body, #board-content, .gridster {
  background-color: #0b1324 !important;
  background-image: url("${STUD_TILE_BG}"), radial-gradient(circle at 50% 0%, #193159 0%, #0b1324 72%) !important;
}
.gridster ul li, .gridster .gs-w {
  background: transparent !important;
  border: none !important;
  box-shadow: none !important;
  overflow: visible !important;
}
.gridster ul li > header {
  display: none !important;
}
.gridster ul li .sub-section,
.gridster ul li .section,
.gridster ul li .html-widget,
.gridster ul li .tw-tr {
  padding: 0 !important;
  margin: 0 !important;
  background: transparent !important;
  border: none !important;
  overflow: visible !important;
}

/* ── Roblox Stud Window Frame ── */
.rs-win {
  font-family: "Kanit", "Segoe UI", Tahoma, sans-serif;
  background-color: #101624;
  background-image: url("${STUD_TILE_DARK}");
  border: 3px solid #06080d;
  border-radius: 8px;
  box-shadow: 0 6px 0 #05070c, 0 10px 22px rgba(0,0,0,0.5), inset 0 0 0 2px rgba(255,255,255,0.07);
  overflow: hidden;
  color: #ffffff;
  box-sizing: border-box;
  width: 100%;
  height: 100%;
  display: flex;
  flex-direction: column;
}
.rs-win * { box-sizing: border-box; }

/* ── Classic Roblox Outlined Text ── */
.rs-out {
  color: #ffffff;
  font-weight: 800;
  text-shadow:
    -1.5px -1.5px 0 #06080d,
     1.5px -1.5px 0 #06080d,
    -1.5px  1.5px 0 #06080d,
     1.5px  1.5px 0 #06080d,
     0px    2.5px 0 #06080d;
  letter-spacing: 0.2px;
}
.rs-out-sm {
  color: #ffffff;
  font-weight: 700;
  text-shadow:
    -1px -1px 0 #06080d,
     1px -1px 0 #06080d,
    -1px  1px 0 #06080d,
     1px  1px 0 #06080d,
     0px  1.8px 0 #06080d;
}

/* ── Glossy Stud Surface Variants ── */
.rs-stud-blue   { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #5ce1ff 0%, #1ea6ff 48%, #0a6ce0 100%); }
.rs-stud-gold   { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #fff176 0%, #ffd026 48%, #e08d00 100%); }
.rs-stud-green  { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #7cff88 0%, #2ee64d 48%, #0e9e2a 100%); }
.rs-stud-red    { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #ff7a85 0%, #ff3347 48%, #b30e21 100%); }
.rs-stud-purple { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #f37cff 0%, #c63bff 48%, #7715c7 100%); }
.rs-stud-orange { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #ffc266 0%, #ff881a 48%, #c94e00 100%); }
.rs-stud-indigo { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #889dff 0%, #4c62db 48%, #293899 100%); }
.rs-stud-teal   { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #5ff5d4 0%, #1ec4a3 48%, #0e7a67 100%); }
.rs-stud-slate  { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #b8c2cf 0%, #7d8999 48%, #4d5663 100%); }
.rs-stud-dark   { background-image: url("${STUD_TILE_LIGHT}"), linear-gradient(180deg, #3c4659 0%, #262e3d 48%, #181e29 100%); }

/* ── Window Header Bar (like Shop / Upgrades / Rebirth) ── */
.rs-hdr {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 6px 8px;
  border-bottom: 3px solid #06080d;
  box-shadow: inset 0 3px 0 rgba(255,255,255,0.45), inset 0 -3px 0 rgba(0,0,0,0.28);
  min-height: 40px;
}
.rs-hdr-left {
  display: flex;
  align-items: center;
  gap: 8px;
  min-width: 0;
}
.rs-ico {
  width: 26px;
  height: 26px;
  border-radius: 4px;
  background: rgba(255,255,255,0.28);
  border: 2px solid #06080d;
  box-shadow: inset 0 2px 0 rgba(255,255,255,0.5), 0 2px 0 rgba(0,0,0,0.35);
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}
.rs-title {
  font-size: 16px;
  line-height: 1.1;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.rs-badge {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  padding: 2px 9px;
  min-height: 24px;
  border-radius: 4px;
  border: 2px solid #06080d;
  box-shadow: inset 0 2px 0 rgba(255,255,255,0.45), inset 0 -2px 0 rgba(0,0,0,0.28), 0 2px 0 rgba(0,0,0,0.45);
  font-size: 12px;
  line-height: 1;
  white-space: nowrap;
  flex-shrink: 0;
}

/* ── Body & Sub-Cards ── */
.rs-body {
  padding: 8px 10px;
  flex: 1;
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  gap: 6px;
}
.rs-card {
  border: 2.5px solid #06080d;
  border-radius: 6px;
  box-shadow: inset 0 2px 0 rgba(255,255,255,0.4), inset 0 -3px 0 rgba(0,0,0,0.3), 0 3px 0 rgba(0,0,0,0.45);
  padding: 8px 10px;
}
.rs-inset {
  background: rgba(8, 12, 22, 0.72);
  border: 2px solid #06080d;
  border-radius: 6px;
  box-shadow: inset 0 2px 6px rgba(0,0,0,0.65);
  padding: 8px 10px;
}
.rs-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
}
.rs-grid2 {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 8px;
}
.rs-grid3 {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 6px;
}
.rs-pill {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  padding: 3px 10px;
  border-radius: 5px;
  border: 2px solid #06080d;
  box-shadow: inset 0 2px 0 rgba(255,255,255,0.45), inset 0 -2px 0 rgba(0,0,0,0.3), 0 2px 0 rgba(0,0,0,0.45);
  font-size: 12px;
  font-weight: 800;
  min-width: 72px;
  text-align: center;
}
.rs-bar-track {
  flex: 1;
  height: 18px;
  background: #0a0e18;
  border: 2px solid #06080d;
  border-radius: 5px;
  box-shadow: inset 0 2px 5px rgba(0,0,0,0.8);
  overflow: hidden;
  position: relative;
}
.rs-bar-fill {
  height: 100%;
  border-right: 2px solid #06080d;
  box-shadow: inset 0 2px 0 rgba(255,255,255,0.45), inset 0 -2px 0 rgba(0,0,0,0.28);
  transition: width 0.35s ease;
}
.rs-wait {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  text-align: center;
  flex: 1;
  padding: 14px;
  color: #a9b8d4;
  font-size: 13px;
  gap: 6px;
}
`;

// ── Shared Helper JS injected inside every widget ──
const HELPERS = `
var G_CLS={sleep:"rs-stud-indigo",study:"rs-stud-teal",entertainment:"rs-stud-orange",eating:"rs-stud-gold",outside:"rs-stud-blue",other:"rs-stud-slate"};
var G_HEX={sleep:"#4c62db",study:"#1ec4a3",entertainment:"#ff881a",eating:"#ffd026",outside:"#1ea6ff",other:"#7d8999"};
var G_TH={sleep:"นอน",study:"เรียน/งาน",entertainment:"บันเทิง",eating:"กิน",outside:"ข้างนอก",other:"อื่น ๆ"};
var G_ANG={sleep:15,study:45,entertainment:75,eating:105,outside:135,other:165};
function hm(t){return t?new Date(t*1000).toLocaleTimeString("th-TH",{hour:"2-digit",minute:"2-digit",timeZone:"Asia/Bangkok"}):"-";}
function durStr(m){m=Math.max(0,Math.round(m||0));var h=Math.floor(m/60),r=m%60;return h>0?(h+" ชม. "+r+" น."):(r+" นาที");}
function svgIco(pathD){return '<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="#fff" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round" style="filter:drop-shadow(0 1.5px 0 #000)">'+pathD+'</svg>';}
function winWrap(hdrCls, icoD, title, badgeCls, badgeTxt, bodyHtml){
  return '<div class="rs-win">'
    +'<div class="rs-hdr '+hdrCls+'">'
      +'<div class="rs-hdr-left"><div class="rs-ico">'+svgIco(icoD)+'</div><span class="rs-title rs-out">'+title+'</span></div>'
      +(badgeTxt?'<span class="rs-badge rs-out-sm '+badgeCls+'">'+badgeTxt+'</span>':'')
    +'</div>'
    +'<div class="rs-body">'+bodyHtml+'</div>'
  +'</div>';
}
`;

const html = (code, height = 6) => ({
  type: "html",
  settings: { html: "${(function(){\n" + code + "\n})()}", height },
});

// ── 1. กิจกรรมตอนนี้ (Hero Card + Live DayDial SVG Needle) ──
const activityWidget = `
var cssTag = '<style id="daydial-stud-css">' + ${JSON.stringify(SHARED_CSS)} + '</style>';
${HELPERS}
var s = ${S} || {};
var online = (${D} && ${D}["status"] == 1);
if (!s.activity) {
  return cssTag + winWrap("rs-stud-blue", '<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>', "กิจกรรมตอนนี้", online?"rs-stud-green":"rs-stud-red", online?"ONLINE":"WAIT",
    '<div class="rs-wait"><div class="rs-pill rs-stud-dark rs-out-sm">WAITING</div><div>รอ gw1 ส่งข้อมูล activity...</div></div>');
}
var g = s.group || "other";
var cls = G_CLS[g] || "rs-stud-slate";
var ang = G_ANG[g] || 165;
var mins = s.since ? Math.max(0, Math.round(((s.ts || s.state_ts) - s.since) / 60)) : 0;

// Build live 6-sector semi-circle DayDial SVG (15°..165° mapped left->right)
var segColors = ["#4c62db","#1ec4a3","#ff881a","#ffd026","#1ea6ff","#7d8999"];
var segs = "";
for (var i = 0; i < 6; i++) {
  var a1 = Math.PI - (i * Math.PI / 6);
  var a2 = Math.PI - ((i + 1) * Math.PI / 6);
  var rO = 48, rI = 26, cx = 56, cy = 54;
  var x1 = cx + rO * Math.cos(a1), y1 = cy - rO * Math.sin(a1);
  var x2 = cx + rO * Math.cos(a2), y2 = cy - rO * Math.sin(a2);
  var x3 = cx + rI * Math.cos(a2), y3 = cy - rI * Math.sin(a2);
  var x4 = cx + rI * Math.cos(a1), y4 = cy - rI * Math.sin(a1);
  segs += '<path d="M'+x1.toFixed(1)+' '+y1.toFixed(1)+' A'+rO+' '+rO+' 0 0 1 '+x2.toFixed(1)+' '+y2.toFixed(1)+' L'+x3.toFixed(1)+' '+y3.toFixed(1)+' A'+rI+' '+rI+' 0 0 0 '+x4.toFixed(1)+' '+y4.toFixed(1)+' Z" fill="'+segColors[i]+'" stroke="#06080d" stroke-width="2"/>';
}
var rad = (180 - ang) * Math.PI / 180;
var nx = 56 + 40 * Math.cos(rad), ny = 54 - 40 * Math.sin(rad);
var dialSvg = '<svg width="112" height="62" viewBox="0 0 112 62" style="flex-shrink:0">'
  + segs
  + '<line x1="56" y1="54" x2="'+nx.toFixed(1)+'" y2="'+ny.toFixed(1)+'" stroke="#06080d" stroke-width="6.5" stroke-linecap="round"/>'
  + '<line x1="56" y1="54" x2="'+nx.toFixed(1)+'" y2="'+ny.toFixed(1)+'" stroke="#ffffff" stroke-width="3" stroke-linecap="round"/>'
  + '<circle cx="56" cy="54" r="7" fill="#ffd026" stroke="#06080d" stroke-width="2.5"/>'
  + '</svg>';

var flags = "";
if (s.private) flags += '<span class="rs-badge rs-stud-gold rs-out-sm" style="margin-left:4px">PRIVATE</span>';
if (s.manual)  flags += '<span class="rs-badge rs-stud-purple rs-out-sm" style="margin-left:4px">MANUAL</span>';

var body = ''
  + '<div class="rs-card '+cls+'" style="display:flex;align-items:center;justify-content:space-between;gap:10px;padding:10px 12px">'
    + '<div style="min-width:0">'
      + '<div class="rs-out-sm" style="font-size:11px;opacity:0.95;text-transform:uppercase">CURRENT ACTIVITY '+flags+'</div>'
      + '<div class="rs-out" style="font-size:32px;line-height:1.08;text-transform:uppercase;word-break:break-word">'+s.activity+'</div>'
      + '<div class="rs-out-sm" style="font-size:14px;margin-top:3px">กลุ่ม '+(G_TH[g]||g)+' <span style="opacity:0.9">('+g+' · '+ang+'°)</span></div>'
    + '</div>'
    + dialSvg
  + '</div>'
  + '<div class="rs-grid3">'
    + '<div class="rs-inset" style="text-align:center"><div style="font-size:11px;color:#8fa3c7">เริ่มเวลา</div><div class="rs-out-sm" style="font-size:15px">'+hm(s.since)+'</div></div>'
    + '<div class="rs-inset" style="text-align:center"><div style="font-size:11px;color:#8fa3c7">ต่อเนื่อง</div><div class="rs-out-sm" style="font-size:15px;color:#7cff88">'+durStr(mins)+'</div></div>'
    + '<div class="rs-inset" style="text-align:center"><div style="font-size:11px;color:#8fa3c7">อัปเดต</div><div class="rs-out-sm" style="font-size:15px">'+hm(s.ts)+'</div></div>'
  + '</div>';

return cssTag + winWrap("rs-stud-blue", '<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>', "กิจกรรมตอนนี้", online?"rs-stud-green":"rs-stud-red", online?"LIVE":"OFFLINE", body);
`;

// ── 2. โต๊ะ (gw1: LDR + Ultrasonic) ──
const deskWidget = `
${HELPERS}
var s = ${S} || {};
var light = s.light;
var hasLight = light !== null && light !== undefined;
var pct = hasLight ? Math.max(0, Math.min(100, Math.round(light / 4095 * 100))) : 0;
var isDark = (s.light_dark !== null && s.light_dark !== undefined) ? !!s.light_dark : (hasLight && light <= 1500);
var deskValid = !!s.desk_valid;
var atDesk = !!(s.desk_present && deskValid);
var dist = (s.dist_cm != null && s.dist_cm < 999) ? (s.dist_cm + " cm") : "—";

var body = ''
  + '<div class="rs-card '+(isDark ? "rs-stud-indigo" : "rs-stud-gold")+'">'
    + '<div class="rs-row" style="margin-bottom:6px">'
      + '<span class="rs-out-sm" style="font-size:13px">แสงที่โต๊ะ (LDR)</span>'
      + '<span class="rs-badge rs-out-sm '+(isDark ? "rs-stud-dark" : "rs-stud-green")+'">'+(hasLight ? (isDark ? "มืด (DARK)" : "สว่าง (LIGHT)") : "—")+'</span>'
    + '</div>'
    + '<div class="rs-row">'
      + '<div class="rs-bar-track"><div class="rs-bar-fill '+(isDark ? "rs-stud-purple" : "rs-stud-orange")+'" style="width:'+pct+'%"></div></div>'
      + '<span class="rs-out" style="font-size:18px;min-width:54px;text-align:right">'+(hasLight ? light : "—")+'</span>'
    + '</div>'
    + '<div class="rs-out-sm" style="font-size:10.5px;opacity:0.9;margin-top:3px">ADC 0–4095 ('+pct+'%)</div>'
  + '</div>'
  + '<div class="rs-grid2">'
    + '<div class="rs-card '+(atDesk ? "rs-stud-green" : "rs-stud-dark")+'" style="text-align:center">'
      + '<div class="rs-out-sm" style="font-size:11px;opacity:0.95">มีคนที่โต๊ะ</div>'
      + '<div class="rs-out" style="font-size:20px;margin-top:2px">'+(deskValid ? (atDesk ? "มีคน" : "ว่าง") : "ไม่มีค่า")+'</div>'
    + '</div>'
    + '<div class="rs-card rs-stud-blue" style="text-align:center">'
      + '<div class="rs-out-sm" style="font-size:11px;opacity:0.95">ระยะ Ultrasonic</div>'
      + '<div class="rs-out" style="font-size:20px;margin-top:2px">'+dist+'</div>'
    + '</div>'
  + '</div>';

return winWrap("rs-stud-gold", '<rect x="3" y="4" width="18" height="12" rx="2"/><path d="M8 20h8M12 16v4"/>', "โต๊ะ (gw1)", atDesk?"rs-stud-green":"rs-stud-slate", atDesk?"AT DESK":"EMPTY", body);
`;

// ── 3. สถานะอุปกรณ์ (5 Nodes Upgrade-Row Style) ──
const devicesWidget = `
${HELPERS}
var s = ${S} || {};
var on = s.online || {};
var gwOn = (${D} && ${D}["status"] == 1);
var list = [
  {name:"gw1 (NETPIE)",       sub:"ESP32 Gateway · TLS", ok:gwOn},
  {name:"bed1",               sub:"Sensor Node · เตียง",  ok:!!on.bed1},
  {name:"cam1",               sub:"ESP32-CAM · YOLO",    ok:!!on.cam1},
  {name:"laptop (Mosquitto)", sub:"Local Broker",        ok:!!on.laptop},
  {name:"pc1",                sub:"PC Activity Watcher", ok:!!on.pc1}
];
var cnt = 0; list.forEach(function(x){ if(x.ok) cnt++; });
var rows = "";
list.forEach(function(x){
  rows += '<div class="rs-inset rs-row" style="padding:4px 8px">'
    + '<div style="min-width:0"><div class="rs-out-sm" style="font-size:12.5px;line-height:1.1">'+x.name+'</div><div style="font-size:9.5px;color:#8fa3c7">'+x.sub+'</div></div>'
    + '<span class="rs-pill rs-out-sm '+(x.ok ? "rs-stud-green" : "rs-stud-red")+'">'+(x.ok ? "ONLINE" : "OFFLINE")+'</span>'
  + '</div>';
});
return winWrap("rs-stud-green", '<path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><circle cx="12" cy="20" r="1"/>', "สถานะอุปกรณ์", cnt>0?"rs-stud-gold":"rs-stud-red", cnt+" / 5 ON", rows);
`;

// ── 4. วันนี้ 6 กลุ่ม (Glossy Stud XP Progress Bars) ──
const todayWidget = `
${HELPERS}
var s = ${S} || {};
var t = s.today_min;
if (!t) {
  return winWrap("rs-stud-orange", '<path d="M3 3v18h18"/><path d="M7 14l4-4 3 3 5-6"/>', "วันนี้ (6 กลุ่ม)", "rs-stud-dark", "—",
    '<div class="rs-wait">รอข้อมูล today_min จาก gw1...</div>');
}
var keys = ["sleep","study","entertainment","eating","outside","other"];
var max = 1, total = 0;
keys.forEach(function(k){ var v = t[k] || 0; max = Math.max(max, v); total += v; });

var rows = "";
keys.forEach(function(k){
  var v = t[k] || 0;
  var pct = v > 0 ? Math.max(6, Math.round(v / max * 100)) : 0;
  rows += '<div class="rs-row" style="gap:6px">'
    + '<span class="rs-out-sm" style="width:68px;font-size:12.5px;flex-shrink:0">'+G_TH[k]+'</span>'
    + '<div class="rs-bar-track"><div class="rs-bar-fill '+G_CLS[k]+'" style="width:'+pct+'%"></div></div>'
    + '<span class="rs-badge rs-out-sm '+(v>0 ? G_CLS[k] : "rs-stud-dark")+'" style="min-width:86px;font-size:11.5px">'+Math.floor(v/60)+' ชม. '+(v%60)+' น.</span>'
  + '</div>';
});
var footer = '<div class="rs-row" style="margin-top:2px;font-size:11px;color:#9cb0d4"><span>วันที่ '+(s.day||"-")+'</span><span>รวมทั้งหมด <b style="color:#ffd026">'+durStr(total)+'</b></span></div>';
return winWrap("rs-stud-orange", '<rect x="3" y="10" width="4" height="10"/><rect x="10" y="6" width="4" height="14"/><rect x="17" y="3" width="4" height="17"/>', "วันนี้ (6 กลุ่ม)", "rs-stud-gold", s.day||"TODAY", rows + footer);
`;

// ── 5. เหตุการณ์ล่าสุด (Magenta / Purple Stud Card — Rebirth Style) ──
const lastEventWidget = `
${HELPERS}
var s = ${S} || {};
var e = s.last_event;
if (!e || !e.activity) {
  var emptyBody = '<div class="rs-inset rs-wait">'
    + '<span class="rs-pill rs-stud-purple rs-out-sm">NO EVENT YET</span>'
    + '<div style="line-height:1.4">ยังไม่มีกิจกรรมที่ปิด<br><span style="font-size:11.5px;color:#7e92b8">(gw1 ส่ง last_event เมื่อเปลี่ยนกิจกรรมที่นาน ≥ 1 นาที)</span></div>'
  + '</div>';
  return winWrap("rs-stud-purple", '<polygon points="12 2 15 9 22 9 16.5 14 18.5 21 12 17 5.5 21 7.5 14 2 9 9 9"/>', "เหตุการณ์ล่าสุด", "rs-stud-dark", "WAIT", emptyBody);
}
var g = e.group || "other";
var cls = G_CLS[g] || "rs-stud-slate";
var mins = Math.round((e.duration_s || 0) / 60);
var badge = "#" + (e.event_no || 1) + (e.event_rev > 1 ? (" · R" + e.event_rev) : "");

var body = ''
  + '<div class="rs-card '+cls+'">'
    + '<div class="rs-row">'
      + '<span class="rs-out-sm" style="font-size:11px;opacity:0.95">CLOSED ACTIVITY</span>'
      + (e.multitask ? '<span class="rs-badge rs-stud-red rs-out-sm">MULTITASK</span>' : '')
    + '</div>'
    + '<div class="rs-out" style="font-size:26px;line-height:1.1;text-transform:uppercase;margin-top:2px">'+e.activity+'</div>'
    + '<div class="rs-out-sm" style="font-size:13px">กลุ่ม '+(G_TH[g]||g)+' ('+g+')</div>'
  + '</div>'
  + '<div class="rs-grid2">'
    + '<div class="rs-inset" style="text-align:center"><div style="font-size:11px;color:#8fa3c7">ช่วงเวลา</div><div class="rs-out-sm" style="font-size:15px">'+hm(e.start)+' – '+hm(e.end)+'</div></div>'
    + '<div class="rs-inset" style="text-align:center"><div style="font-size:11px;color:#8fa3c7">ระยะเวลา</div><div class="rs-out-sm" style="font-size:15px;color:#ffd026">'+durStr(mins)+'</div></div>'
  + '</div>';

return winWrap("rs-stud-purple", '<polygon points="12 2 15 9 22 9 16.5 14 18.5 21 12 17 5.5 21 7.5 14 2 9 9 9"/>', "เหตุการณ์ล่าสุด", "rs-stud-gold", badge, body);
`;

// ── 6. bed1 → gw1 (ESP-NOW Direct Link, Zero Clipping!) ──
const bed1Widget = `
${HELPERS}
var s = ${S} || {};
var b = s.bed1 || {};
var on = s.online || {};
var onBed = (b.on_bed == 1);
var shower = !!b.shower_on;
var espOn = !!on.bed1_espnow;
var via = (b.via || "—").toUpperCase();
var seq = (b.seq != null) ? b.seq : "—";
var vib = (b.vib != null) ? b.vib : 0;
var rxEsp = (b.rx_espnow != null) ? b.rx_espnow : 0;
var rxMqtt = (b.rx_mqtt != null) ? b.rx_mqtt : 0;

var body = ''
  + '<div class="rs-grid3">'
    + '<div class="rs-card '+(onBed ? "rs-stud-indigo" : "rs-stud-dark")+'" style="text-align:center;padding:7px 4px">'
      + '<div class="rs-out-sm" style="font-size:10.5px">บนเตียง (IR)</div>'
      + '<div class="rs-out" style="font-size:14px;margin-top:2px">'+(onBed ? "อยู่บนเตียง" : "ไม่อยู่")+'</div>'
    + '</div>'
    + '<div class="rs-card '+(shower ? "rs-stud-blue" : "rs-stud-dark")+'" style="text-align:center;padding:7px 4px">'
      + '<div class="rs-out-sm" style="font-size:10.5px">อาบน้ำ (ปุ่ม)</div>'
      + '<div class="rs-out" style="font-size:14px;margin-top:2px">'+(shower ? "อาบน้ำ" : "ปิด")+'</div>'
    + '</div>'
    + '<div class="rs-card '+(espOn ? "rs-stud-green" : "rs-stud-red")+'" style="text-align:center;padding:7px 4px">'
      + '<div class="rs-out-sm" style="font-size:10.5px">ESP-NOW</div>'
      + '<div class="rs-out" style="font-size:14px;margin-top:2px">'+(espOn ? "ONLINE" : "OFFLINE")+'</div>'
    + '</div>'
  + '</div>'
  + '<div class="rs-grid2">'
    + '<div class="rs-inset rs-row" style="padding:6px 9px"><span style="font-size:11.5px;color:#8fa3c7">มาทาง</span><span class="rs-badge rs-out-sm rs-stud-blue">'+via+'</span></div>'
    + '<div class="rs-inset rs-row" style="padding:6px 9px"><span style="font-size:11.5px;color:#8fa3c7">seq / vib</span><span class="rs-out-sm" style="font-size:13.5px">#'+seq+' · '+vib+'</span></div>'
  + '</div>'
  + '<div class="rs-inset rs-row" style="padding:6px 10px">'
    + '<span style="font-size:12px;color:#8fa3c7">รับทาง ESP-NOW / MQTT</span>'
    + '<span class="rs-badge rs-out-sm rs-stud-gold">'+rxEsp+' / '+rxMqtt+' ข้อความ</span>'
  + '</div>';

return winWrap("rs-stud-red", '<path d="M2 17v-5a2 2 0 0 1 2-2h16a2 2 0 0 1 2 2v5"/><path d="M2 14h20"/><path d="M6 10V7a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v3"/>', "bed1 → gw1 (ESP-NOW)", espOn?"rs-stud-green":"rs-stud-dark", via, body);
`;

// ── Symmetrical 3x2 Grid (all col_width: 2, height: 7 ≈ 280px → zero overlap/clipping!) ──
const panes = [
  { title: "กิจกรรมตอนนี้",  col_width: 2, widgets: [html(activityWidget, 7)] },
  { title: "โต๊ะ (gw1)",      col_width: 2, widgets: [html(deskWidget, 7)] },
  { title: "สถานะอุปกรณ์",    col_width: 2, widgets: [html(devicesWidget, 7)] },
  { title: "วันนี้ (6 กลุ่ม)", col_width: 2, widgets: [html(todayWidget, 7)] },
  { title: "เหตุการณ์ล่าสุด",  col_width: 2, widgets: [html(lastEventWidget, 7)] },
  { title: "bed1 → gw1",      col_width: 2, widgets: [html(bed1Widget, 7)] },
];

// Pack panes cleanly for every Freeboard column width 1..16
const paneRows = (p) => 1 + Math.ceil(2.45 * p.widgets.reduce((s, w) => s + w.settings.height, 0));
function layout(panes) {
  const row = panes.map(() => ({})), col = panes.map(() => ({}));
  for (let n = 1; n <= 16; n++) {
    const h = Array(n).fill(1);
    panes.forEach((p, i) => {
      const cw = Math.min(p.col_width, n);
      let best = 0, bestTop = Infinity;
      for (let c = 0; c + cw <= n; c++) {
        const top = Math.max(...h.slice(c, c + cw));
        if (top < bestTop) { bestTop = top; best = c; }
      }
      row[i][n] = bestTop; col[i][n] = best + 1;
      for (let c = best; c < best + cw; c++) h[c] = bestTop + paneRows(p);
    });
  }
  return panes.map((p, i) => Object.assign({ width: 1, row: row[i], col: col[i] }, p));
}

// Preserve original NETPIE2020 dashboard metadata & datasources
let baseMeta = {
  version: 1,
  allow_edit: true,
  plugins: [],
  datasources: [
    { name: "dash", type: "piedash_datasource", settings: { name: "dash", dashid: "DH169674246727", platform: "NETPIE" } },
    { name: "var",  type: "localstore_datasource", settings: { namespace: "DH169674246727" } },
  ],
  columns: 16,
};
const origPath = path.join(__dirname, "netpie-dashboard.json");
if (fs.existsSync(origPath)) {
  try {
    const orig = JSON.parse(fs.readFileSync(origPath, "utf8"));
    baseMeta = {
      version: orig.version ?? 1,
      allow_edit: orig.allow_edit ?? true,
      plugins: orig.plugins ?? [],
      datasources: orig.datasources ?? baseMeta.datasources,
      columns: orig.columns ?? 16,
    };
  } catch (_) {}
}

const fullDashboard = {
  version: baseMeta.version,
  allow_edit: baseMeta.allow_edit,
  plugins: baseMeta.plugins,
  panes: layout(panes),
  datasources: baseMeta.datasources,
  columns: baseMeta.columns,
};

// ── Build local interactive HTML preview using the EXACT same widget code ──
function buildPreviewHtml() {
  const widgetCodes = panes.map((p) => {
    const raw = p.widgets[0].settings.html
      .replace(/^\$\{\(function\(\)\{\n/, "")
      .replace(/\n\}\)\(\)\}$/, "")
      .replace(/#\["daydial-gw1"\]/g, "MOCK_DEV");
    return raw;
  });

  return `<!DOCTYPE html>
<html lang="th">
<head>
<meta charset="utf-8" />
<meta name="viewport" content="width=device-width, initial-scale=1" />
<title>DayDial — Roblox Stud UI Preview</title>
<style>
  html, body { margin: 0; padding: 0; min-height: 100vh; }
  .top-bar {
    font-family: "Kanit", sans-serif;
    display: flex; flex-wrap: wrap; align-items: center; justify-content: space-between;
    gap: 10px; padding: 12px 20px;
    background: linear-gradient(180deg, #1b2845 0%, #0e1629 100%);
    border-bottom: 3px solid #06080d;
    box-shadow: 0 4px 12px rgba(0,0,0,0.45);
  }
  .demo-btns { display: flex; flex-wrap: wrap; gap: 6px; }
  .demo-btns button {
    font-family: "Kanit", sans-serif; cursor: pointer;
    padding: 4px 11px; border-radius: 5px; border: 2px solid #06080d;
    color: #fff; font-weight: 800; font-size: 12.5px;
    text-shadow: -1px -1px 0 #000, 1px -1px 0 #000, -1px 1px 0 #000, 1px 1px 0 #000;
    box-shadow: inset 0 2px 0 rgba(255,255,255,0.45), 0 2px 0 #06080d;
  }
  .demo-btns button:active { transform: translateY(1px); }
  .board {
    max-width: 1320px; margin: 18px auto; padding: 0 16px 28px;
    display: grid; grid-template-columns: repeat(3, minmax(300px, 1fr));
    gap: 16px;
  }
  @media (max-width: 1024px) { .board { grid-template-columns: repeat(2, 1fr); } }
  @media (max-width: 680px)  { .board { grid-template-columns: 1fr; } }
</style>
</head>
<body>
  <div class="top-bar">
    <div style="display:flex;align-items:center;gap:10px">
      <span class="rs-out" style="font-size:22px">DayDial · gw1 dashboard</span>
      <span class="rs-badge rs-stud-green rs-out-sm">ROBLOX STUD UI</span>
    </div>
    <div class="demo-btns">
      <button class="rs-stud-teal"   onclick="setPreset('reading')">Reading (45°)</button>
      <button class="rs-stud-gold"   onclick="setPreset('eating')">Eating (105°)</button>
      <button class="rs-stud-indigo" onclick="setPreset('sleeping')">Sleeping (15°)</button>
      <button class="rs-stud-orange" onclick="setPreset('game')">Game (75°)</button>
      <button class="rs-stud-slate"  onclick="setPreset('desk')">Desk (165°)</button>
      <button class="rs-stud-purple" onclick="setPreset('private')">Private</button>
    </div>
  </div>
  <div class="board" id="board"></div>
<script>
const now = Math.floor(Date.now() / 1000);
const PRESETS = {
  reading:  { status: 1, shadow: { activity:"reading", group:"study", since:now-2700, ts:now, day:"2026-12-05", light:2680, light_dark:false, dist_cm:54, desk_present:true, desk_valid:true, private:false, manual:"", today_min:{sleep:450,study:185,entertainment:65,eating:45,outside:50,other:95}, last_event:{event_no:14,event_rev:1,activity:"eating",group:"eating",start:now-4800,end:now-2700,duration_s:2100,multitask:0}, online:{bed1:true,bed1_espnow:true,cam1:true,laptop:true,pc1:true}, bed1:{on_bed:0,shower_on:false,via:"espnow",seq:672,vib:0,rx_espnow:377,rx_mqtt:0} } },
  eating:   { status: 1, shadow: { activity:"eating", group:"eating", since:now-900, ts:now, day:"2026-12-05", light:3120, light_dark:false, dist_cm:48, desk_present:true, desk_valid:true, private:false, manual:"", today_min:{sleep:450,study:185,entertainment:65,eating:60,outside:50,other:95}, last_event:{event_no:15,event_rev:1,activity:"reading",group:"study",start:now-3600,end:now-900,duration_s:2700,multitask:1}, online:{bed1:true,bed1_espnow:true,cam1:true,laptop:true,pc1:true}, bed1:{on_bed:0,shower_on:false,via:"espnow",seq:689,vib:0,rx_espnow:394,rx_mqtt:0} } },
  sleeping: { status: 1, shadow: { activity:"sleeping", group:"sleep", since:now-7200, ts:now, day:"2026-12-05", light:420, light_dark:true, dist_cm:248, desk_present:false, desk_valid:true, private:false, manual:"", today_min:{sleep:510,study:185,entertainment:65,eating:45,outside:50,other:95}, last_event:{event_no:16,event_rev:2,activity:"game",group:"entertainment",start:now-10800,end:now-7200,duration_s:3600,multitask:0}, online:{bed1:true,bed1_espnow:true,cam1:true,laptop:false,pc1:false}, bed1:{on_bed:1,shower_on:false,via:"espnow",seq:710,vib:0,rx_espnow:415,rx_mqtt:0} } },
  game:     { status: 1, shadow: { activity:"game", group:"entertainment", since:now-3900, ts:now, day:"2026-12-05", light:1890, light_dark:false, dist_cm:61, desk_present:true, desk_valid:true, private:false, manual:"", today_min:{sleep:450,study:185,entertainment:130,eating:45,outside:50,other:95}, last_event:{event_no:17,event_rev:1,activity:"work",group:"study",start:now-7500,end:now-3900,duration_s:3600,multitask:0}, online:{bed1:true,bed1_espnow:true,cam1:true,laptop:true,pc1:true}, bed1:{on_bed:0,shower_on:false,via:"espnow",seq:735,vib:1,rx_espnow:440,rx_mqtt:0} } },
  desk:     { status: 1, shadow: { activity:"desk", group:"other", since:now-6960, ts:now, day:"2026-12-03", light:4095, light_dark:false, dist_cm:67, desk_present:true, desk_valid:true, private:false, manual:"", today_min:{sleep:0,study:0,entertainment:0,eating:0,outside:0,other:1307}, last_event:null, online:{bed1:false,bed1_espnow:false,cam1:false,laptop:true,pc1:false}, bed1:{on_bed:0,shower_on:false,via:"espnow",seq:672,vib:0,rx_espnow:377,rx_mqtt:0} } },
  private:  { status: 1, shadow: { activity:"private", group:"other", since:now-420, ts:now, day:"2026-12-05", light:2100, light_dark:false, dist_cm:55, desk_present:true, desk_valid:true, private:true, manual:"", today_min:{sleep:450,study:185,entertainment:65,eating:45,outside:50,other:102}, last_event:{event_no:18,event_rev:1,activity:"reading",group:"study",start:now-2220,end:now-420,duration_s:1800,multitask:0}, online:{bed1:true,bed1_espnow:true,cam1:false,laptop:true,pc1:true}, bed1:{on_bed:0,shower_on:true,via:"espnow",seq:750,vib:0,rx_espnow:455,rx_mqtt:0} } }
};
let MOCK_DEV = PRESETS.reading;
const WIDGETS = [
${widgetCodes.map((c) => "  function(){\n" + c + "\n  }").join(",\n")}
];
function render() {
  const b = document.getElementById("board");
  b.innerHTML = WIDGETS.map(fn => '<div style="min-height:245px;display:flex">' + fn() + '</div>').join("");
}
function setPreset(k) { MOCK_DEV = PRESETS[k]; render(); }
render();
</script>
</body>
</html>`;
}

if (require.main === module) {
  const outJson = path.join(__dirname, "netpie-dashboard-stud.json");
  const outPrev = path.join(__dirname, "preview-stud.html");
  fs.writeFileSync(outJson, JSON.stringify(fullDashboard, null, 2), "utf8");
  fs.writeFileSync(outPrev, buildPreviewHtml(), "utf8");
  console.log("Generated:", outJson);
  console.log("Generated:", outPrev);
}

module.exports = fullDashboard;
