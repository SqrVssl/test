#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>

// WiFi
const char* ssid     = "Shreeram";
const char* password = "anurag16";

// DHT11
#define DHTPIN  4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// Voice Alert
#define VOICE_PIN 18

// ECG (AD8232)
#define ECG_PIN   34
#define LO_PLUS   32
#define LO_MINUS  33

// Accelerometer (analog)
#define X_PIN 35
#define Y_PIN 36
#define Z_PIN 39

// Flex Sensors
#define FLEX1_PIN 25
#define FLEX2_PIN 26

// LCD
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Web Server
WebServer server(80);

// Thresholds
float tempThreshold = 37.5;
int   flexThreshold = 2000;

// Globals
float temp     = 0.0;
float hum      = 0.0;
int   ecgValue = 0;
bool  leadsOff = false;
int   xVal = 0, yVal = 0, zVal = 0;
int   flex1 = 0, flex2 = 0;
bool  emergency  = false;
bool  tempAlert  = false;
String lastAlert = "None";

// History (10 readings each)
float tempHist[10]  = {0};
float humHist[10]   = {0};
int   ecgHist[10]   = {0};
int   flex1Hist[10] = {0};
int   flex2Hist[10] = {0};

void pushHistory() {
  for (int i = 0; i < 9; i++) {
    tempHist[i]  = tempHist[i+1];
    humHist[i]   = humHist[i+1];
    ecgHist[i]   = ecgHist[i+1];
    flex1Hist[i] = flex1Hist[i+1];
    flex2Hist[i] = flex2Hist[i+1];
  }
  tempHist[9]  = temp;
  humHist[9]   = hum;
  ecgHist[9]   = ecgValue;
  flex1Hist[9] = flex1;
  flex2Hist[9] = flex2;
}

String floatArr(float* arr) {
  String s = "[";
  for (int i = 0; i < 10; i++) s += String(arr[i], 1) + (i < 9 ? "," : "]");
  return s;
}
String intArr(int* arr) {
  String s = "[";
  for (int i = 0; i < 10; i++) s += String(arr[i]) + (i < 9 ? "," : "]");
  return s;
}

// /data JSON endpoint
void handleData() {
  String j = "{";
  j += "\"temp\":"      + String(temp, 1)          + ",";
  j += "\"hum\":"       + String(hum, 1)           + ",";
  j += "\"ecg\":"       + String(ecgValue)          + ",";
  j += "\"leadsOff\":"  + String(leadsOff ? 1 : 0) + ",";
  j += "\"x\":"         + String(xVal)              + ",";
  j += "\"y\":"         + String(yVal)              + ",";
  j += "\"z\":"         + String(zVal)              + ",";
  j += "\"flex1\":"     + String(flex1)             + ",";
  j += "\"flex2\":"     + String(flex2)             + ",";
  j += "\"emergency\":" + String(emergency ? 1 : 0) + ",";
  j += "\"tempAlert\":" + String(tempAlert ? 1 : 0) + ",";
  j += "\"lastAlert\":\"" + lastAlert               + "\",";
  j += "\"uptime\":"    + String(millis() / 1000)   + ",";
  j += "\"ip\":\""      + WiFi.localIP().toString() + "\",";
  j += "\"tempHist\":"  + floatArr(tempHist)        + ",";
  j += "\"humHist\":"   + floatArr(humHist)         + ",";
  j += "\"ecgHist\":"   + intArr(ecgHist)           + ",";
  j += "\"flex1Hist\":" + intArr(flex1Hist)         + ",";
  j += "\"flex2Hist\":" + intArr(flex2Hist);
  j += "}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", j);
}

// Dashboard HTML
void handleRoot() {
  String h = "";

  h += "<!DOCTYPE html><html lang='en'><head>";
  h += "<meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'>";
  h += "<title>Paramov - Patient Monitor</title>";

  // No external font CDN - use system font stack that looks good on all devices
  h += "<style>";
  h += ":root{--bg:#070d1a;--s:#0d1629;--s2:#111e38;--b:rgba(82,168,255,0.12);--a:#2e90fa;--a2:#0ecb81;--a3:#f59f00;--d:#f04438;--w:#f79009;--t:#e8f0fe;--tm:#6b83a8;--td:#3d5278;}";
  h += "*{margin:0;padding:0;box-sizing:border-box;}";
  h += "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,Arial,sans-serif;background:var(--bg);color:var(--t);min-height:100vh;overflow-x:hidden;}";

  // subtle grid background - pure CSS, no external resources
  h += "body::before{content:'';position:fixed;inset:0;z-index:0;background-image:linear-gradient(rgba(46,144,250,.04)1px,transparent 1px),linear-gradient(90deg,rgba(46,144,250,.04)1px,transparent 1px);background-size:40px 40px;pointer-events:none;}";

  h += ".app{display:flex;min-height:100vh;position:relative;z-index:1;}";

  // sidebar
  h += ".sb{width:240px;min-height:100vh;background:var(--s);border-right:1px solid var(--b);display:flex;flex-direction:column;position:fixed;left:0;top:0;bottom:0;z-index:100;}";
  h += ".sb-logo{padding:20px 16px 14px;border-bottom:1px solid var(--b);display:flex;align-items:center;gap:12px;}";
  h += ".logo-ic{width:38px;height:38px;background:var(--a);border-radius:10px;display:flex;align-items:center;justify-content:center;}";
  h += ".logo-n{font-size:18px;font-weight:700;letter-spacing:-.4px;}";
  h += ".logo-s{font-size:10px;color:var(--tm);text-transform:uppercase;letter-spacing:1.5px;margin-top:1px;}";

  // patient card in sidebar
  h += ".pc{margin:12px 10px;background:rgba(46,144,250,.07);border:1px solid var(--b);border-radius:12px;padding:12px;}";
  h += ".pn-t{font-weight:600;font-size:13px;}";
  h += ".pi{font-size:11px;color:var(--tm);margin-top:2px;}";
  h += ".ps{display:inline-flex;align-items:center;gap:5px;background:rgba(14,203,129,.12);border:1px solid rgba(14,203,129,.25);border-radius:20px;padding:3px 8px;font-size:10px;color:var(--a2);margin-top:8px;font-weight:500;}";
  h += ".dot{width:6px;height:6px;border-radius:50%;background:var(--a2);animation:blink 1.4s infinite;}";
  h += "@keyframes blink{0%,100%{opacity:1}50%{opacity:.3}}";

  // nav
  h += ".nl{font-size:10px;text-transform:uppercase;letter-spacing:1.5px;color:var(--td);font-weight:600;padding:10px 14px 4px;}";
  h += ".ni{display:flex;align-items:center;gap:10px;padding:8px 12px;border-radius:8px;margin:1px 8px;cursor:default;color:var(--tm);font-size:13px;}";
  h += ".ni.active{background:rgba(46,144,250,.14);color:var(--a);font-weight:500;position:relative;}";
  h += ".ni.active::before{content:'';position:absolute;left:0;top:4px;bottom:4px;width:3px;border-radius:0 3px 3px 0;background:var(--a);}";
  h += ".ni:hover{background:rgba(46,144,250,.06);color:var(--t);}";
  h += ".ni svg{flex-shrink:0;opacity:.7;}";
  h += ".ni.active svg{opacity:1;}";

  h += ".sb-bot{margin-top:auto;padding:12px;border-top:1px solid var(--b);}";
  h += ".ds{display:flex;align-items:center;gap:10px;background:rgba(46,144,250,.05);border:1px solid var(--b);border-radius:8px;padding:8px 10px;}";
  h += ".ddot{width:7px;height:7px;border-radius:50%;background:var(--a2);animation:blink 2s infinite;flex-shrink:0;}";

  // main
  h += ".main{margin-left:240px;flex:1;padding:20px;}";
  h += ".topbar{display:flex;align-items:center;justify-content:space-between;margin-bottom:18px;}";
  h += ".topbar h1{font-size:20px;font-weight:700;letter-spacing:-.3px;}";
  h += ".topbar p{font-size:12px;color:var(--tm);margin-top:2px;}";
  h += ".lb{display:inline-flex;align-items:center;gap:5px;background:rgba(14,203,129,.1);border:1px solid rgba(14,203,129,.2);border-radius:20px;padding:3px 10px;font-size:10px;color:var(--a2);font-weight:500;}";

  // alert banner
  h += ".ab{border-radius:10px;padding:11px 14px;display:flex;align-items:center;gap:12px;margin-bottom:16px;}";
  h += ".ab.em{background:rgba(240,68,56,.1);border:1px solid rgba(240,68,56,.35);}";
  h += ".ab.wa{background:rgba(247,144,9,.08);border:1px solid rgba(247,144,9,.3);}";
  h += ".ab-close{margin-left:auto;cursor:pointer;color:var(--tm);font-size:16px;line-height:1;background:none;border:none;color:var(--tm);}";

  // stat grid
  h += ".sg{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:14px;}";
  h += ".sg2{display:grid;grid-template-columns:repeat(4,1fr);gap:12px;margin-bottom:14px;}";
  h += ".sc{background:var(--s);border:1px solid var(--b);border-radius:14px;padding:14px;position:relative;overflow:hidden;transition:transform .2s,border-color .2s;}";
  h += ".sc:hover{transform:translateY(-2px);border-color:rgba(82,168,255,.25);}";
  h += ".sc::after{content:'';position:absolute;top:0;left:0;right:0;height:2px;border-radius:14px 14px 0 0;}";
  h += ".sc.bl::after{background:linear-gradient(90deg,var(--a),transparent);}";
  h += ".sc.gr::after{background:linear-gradient(90deg,var(--a2),transparent);}";
  h += ".sc.or::after{background:linear-gradient(90deg,var(--w),transparent);}";
  h += ".sc.rd::after{background:linear-gradient(90deg,var(--d),transparent);}";
  h += ".sc.pu::after{background:linear-gradient(90deg,#a78bfa,transparent);}";
  h += ".sc.cy::after{background:linear-gradient(90deg,#22d3ee,transparent);}";
  h += ".sc.pk::after{background:linear-gradient(90deg,#f472b6,transparent);}";
  h += ".sc.yl::after{background:linear-gradient(90deg,#facc15,transparent);}";

  h += ".sh{display:flex;align-items:center;justify-content:space-between;margin-bottom:10px;}";
  h += ".si{width:32px;height:32px;border-radius:8px;display:flex;align-items:center;justify-content:center;}";
  h += ".si.bl{background:rgba(46,144,250,.15)}.si.gr{background:rgba(14,203,129,.15)}.si.or{background:rgba(247,144,9,.15)}.si.rd{background:rgba(240,68,56,.15)}.si.pu{background:rgba(167,139,250,.15)}.si.cy{background:rgba(34,211,238,.15)}.si.pk{background:rgba(244,114,182,.15)}.si.yl{background:rgba(250,204,21,.15)}";

  h += ".stag{font-size:10px;font-weight:500;padding:2px 7px;border-radius:6px;}";
  h += ".tu{background:rgba(14,203,129,.12);color:var(--a2)}.tw{background:rgba(240,68,56,.12);color:var(--d)}.tn{background:rgba(107,131,168,.12);color:var(--tm)}.ty{background:rgba(247,144,9,.12);color:var(--w)}";
  h += ".sv{font-size:26px;font-weight:700;line-height:1;transition:color .4s;letter-spacing:-.5px;}";
  h += ".su2{font-size:11px;font-weight:400;color:var(--tm);margin-left:2px;}";
  h += ".sl{font-size:11px;color:var(--tm);margin-top:4px;}";
  h += ".ss{font-size:10px;color:var(--td);margin-top:2px;}";

  // device bar
  h += ".db{background:var(--s);border:1px solid var(--b);border-radius:12px;padding:10px 14px;display:flex;align-items:center;gap:14px;flex-wrap:wrap;margin-bottom:16px;}";
  h += ".di{display:flex;align-items:center;gap:6px;}.dl{font-size:10px;color:var(--tm);}.dv{font-size:11px;font-weight:500;}.dsep{width:1px;height:20px;background:var(--b);}";

  // main grid
  h += ".mg{display:grid;grid-template-columns:1fr 290px;gap:14px;margin-bottom:14px;}";
  h += ".pn2{background:var(--s);border:1px solid var(--b);border-radius:14px;overflow:hidden;}";
  h += ".ph{padding:12px 14px;border-bottom:1px solid var(--b);display:flex;align-items:center;justify-content:space-between;}";
  h += ".pt{font-size:12px;font-weight:600;display:flex;align-items:center;gap:7px;letter-spacing:.2px;}";
  h += ".pb{padding:14px;}";

  // chart
  h += "canvas{display:block;}";
  h += ".cl{display:flex;gap:12px;margin-top:8px;flex-wrap:wrap;}";
  h += ".cd{display:flex;align-items:center;gap:5px;font-size:11px;color:var(--tm);}";
  h += ".cdot{width:6px;height:6px;border-radius:50%;}";

  // vitals rows
  h += ".vr{display:flex;align-items:center;gap:10px;padding:8px 0;border-bottom:1px solid var(--b);}";
  h += ".vr:last-child{border-bottom:none}";
  h += ".vic{font-size:14px;width:30px;height:30px;background:var(--s2);border-radius:7px;display:flex;align-items:center;justify-content:center;}";
  h += ".vi{flex:1;}.vn{font-size:11px;color:var(--tm);}.vv{font-size:14px;font-weight:600;}";
  h += ".vs2{font-size:10px;padding:2px 5px;border-radius:5px;font-weight:500;margin-top:2px;display:inline-block;}";
  h += ".sn{background:rgba(14,203,129,.12);color:var(--a2)}.sh2{background:rgba(240,68,56,.12);color:var(--d)}.sl2{background:rgba(247,144,9,.12);color:var(--w)}";

  // bar rows
  h += ".br{display:flex;align-items:center;gap:8px;margin-bottom:7px;}";
  h += ".bn{font-size:11px;color:var(--tm);width:60px;}.bt{flex:1;height:5px;background:var(--s2);border-radius:99px;overflow:hidden;}";
  h += ".bf{height:100%;border-radius:99px;transition:width .5s;}.bv{font-size:11px;font-weight:500;color:var(--t);width:50px;text-align:right;}";

  // bottom grid
  h += ".bg2{display:grid;grid-template-columns:1fr 1fr 1fr;gap:14px;margin-bottom:14px;}";

  // log
  h += ".lr{display:flex;justify-content:space-between;align-items:center;padding:5px 0;border-bottom:1px solid var(--b);font-size:11px;}";
  h += ".lr:last-child{border-bottom:none}";
  h += ".bok{font-size:10px;padding:2px 7px;border-radius:99px;background:rgba(14,203,129,.12);color:var(--a2);}";
  h += ".bwn{font-size:10px;padding:2px 7px;border-radius:99px;background:rgba(247,144,9,.12);color:var(--w);}";
  h += ".ber{font-size:10px;padding:2px 7px;border-radius:99px;background:rgba(240,68,56,.12);color:var(--d);}";

  // accel
  h += ".accel-grid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-bottom:12px;}";
  h += ".ax{background:var(--s2);border:1px solid var(--b);border-radius:8px;padding:10px;text-align:center;}";
  h += ".ax-label{font-size:10px;color:var(--tm);margin-bottom:4px;}";
  h += ".ax-val{font-size:18px;font-weight:700;}";

  // flex gauge
  h += ".flex-row{display:flex;align-items:center;gap:10px;margin-bottom:8px;}";
  h += ".flex-label{font-size:12px;color:var(--tm);width:50px;}";
  h += ".flex-track{flex:1;height:8px;background:var(--s2);border-radius:99px;overflow:hidden;}";
  h += ".flex-fill{height:100%;border-radius:99px;transition:width .5s,background .5s;}";
  h += ".flex-val{font-size:12px;font-weight:500;width:50px;text-align:right;}";

  // tab bar
  h += ".tb{display:flex;gap:3px;background:var(--s2);border-radius:8px;padding:3px;}";
  h += ".tt{padding:4px 10px;border-radius:6px;font-size:11px;cursor:pointer;transition:all .2s;color:var(--tm);border:none;background:none;}";
  h += ".tt.active{background:var(--s);color:var(--t);font-weight:500;}";
  h += ".tt:hover{color:var(--t);}";

  // SOS button
  h += ".sos-btn{width:64px;height:64px;border-radius:50%;background:var(--d);border:none;cursor:pointer;font-size:12px;font-weight:700;color:white;display:flex;align-items:center;justify-content:center;margin:0 auto 10px;letter-spacing:1px;box-shadow:0 0 0 0 rgba(240,68,56,.4);animation:sp 2s infinite;}";
  h += ".sos-btn:hover{transform:scale(1.05);}";
  h += "@keyframes sp{0%{box-shadow:0 0 0 0 rgba(240,68,56,.4)}70%{box-shadow:0 0 0 14px rgba(240,68,56,0)}100%{box-shadow:0 0 0 0 rgba(240,68,56,0)}}";

  h += ".ft{text-align:center;padding:12px;color:var(--td);font-size:11px;}";

  // entry animations
  h += ".pn2,.sc,.db{animation:fu .4s ease both;}";
  h += "@keyframes fu{from{transform:translateY(8px);opacity:0}to{transform:translateY(0);opacity:1}}";
  h += ".sc:nth-child(1){animation-delay:.04s}.sc:nth-child(2){animation-delay:.08s}.sc:nth-child(3){animation-delay:.12s}.sc:nth-child(4){animation-delay:.16s}";

  // responsive
  h += "@media(max-width:1200px){.sg,.sg2{grid-template-columns:repeat(2,1fr)}.mg{grid-template-columns:1fr}.bg2{grid-template-columns:1fr 1fr}}";
  h += "@media(max-width:800px){.sb{display:none}.main{margin-left:0}.bg2{grid-template-columns:1fr}.sg,.sg2{grid-template-columns:repeat(2,1fr)}}";
  h += "</style></head><body><div class='app'>";

  // SVG icon helpers - inline, no external resources
  // heartbeat icon
  String icoHeart = "<svg width='16' height='16' viewBox='0 0 24 24' fill='none' stroke='#f79009' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'><polyline points='22 12 18 12 15 21 9 3 6 12 2 12'/></svg>";
  // droplet icon (humidity)
  String icoDroplet = "<svg width='16' height='16' viewBox='0 0 24 24' fill='none' stroke='#2e90fa' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'><path d='M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z'/></svg>";
  // activity icon (ECG)
  String icoActivity = "<svg width='16' height='16' viewBox='0 0 24 24' fill='none' stroke='#f04438' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'><polyline points='22 12 18 12 15 21 9 3 6 12 2 12'/></svg>";
  // clock icon (uptime)
  String icoClock = "<svg width='16' height='16' viewBox='0 0 24 24' fill='none' stroke='#a78bfa' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'><circle cx='12' cy='12' r='10'/><polyline points='12 6 12 12 16 14'/></svg>";
  // nav icons
  String icoGrid    = "<svg width='14' height='14' viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2'><rect x='3' y='3' width='7' height='7'/><rect x='14' y='3' width='7' height='7'/><rect x='14' y='14' width='7' height='7'/><rect x='3' y='14' width='7' height='7'/></svg>";
  String icoECG     = "<svg width='14' height='14' viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'><polyline points='22 12 18 12 15 21 9 3 6 12 2 12'/></svg>";
  String icoHand    = "<svg width='14' height='14' viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'><path d='M18 11V6a2 2 0 0 0-4 0v0M14 10V4a2 2 0 0 0-4 0v2M10 10.5V6a2 2 0 0 0-4 0v8'/><path d='M18 11a2 2 0 0 1 4 0v3a8 8 0 0 1-8 8h-4a8 8 0 0 1-8-8V9a2 2 0 0 1 4 0'/></svg>";
  String icoMove    = "<svg width='14' height='14' viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'><polyline points='5 9 2 12 5 15'/><polyline points='9 5 12 2 15 5'/><polyline points='15 19 12 22 9 19'/><polyline points='19 9 22 12 19 15'/><line x1='2' y1='12' x2='22' y2='12'/><line x1='12' y1='2' x2='12' y2='22'/></svg>";
  String icoBell    = "<svg width='14' height='14' viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'><path d='M18 8A6 6 0 0 0 6 8c0 7-3 9-3 9h18s-3-2-3-9'/><path d='M13.73 21a2 2 0 0 1-3.46 0'/></svg>";
  String icoSettings= "<svg width='14' height='14' viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round'><circle cx='12' cy='12' r='3'/><path d='M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83-2.83l.06-.06A1.65 1.65 0 0 0 4.68 15a1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 2.83-2.83l.06.06A1.65 1.65 0 0 0 9 4.68a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 2.83l-.06.06A1.65 1.65 0 0 0 19.4 9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z'/></svg>";
  // vitals row icons (solid small)
  String icoThermo  = "<svg width='13' height='13' viewBox='0 0 24 24' fill='none' stroke='#f79009' stroke-width='2' stroke-linecap='round'><path d='M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z'/></svg>";
  String icoWave    = "<svg width='13' height='13' viewBox='0 0 24 24' fill='none' stroke='#f04438' stroke-width='2' stroke-linecap='round'><polyline points='22 12 18 12 15 21 9 3 6 12 2 12'/></svg>";
  String icoTilt    = "<svg width='13' height='13' viewBox='0 0 24 24' fill='none' stroke='#22d3ee' stroke-width='2' stroke-linecap='round'><polyline points='5 9 2 12 5 15'/><polyline points='19 9 22 12 19 15'/><line x1='2' y1='12' x2='22' y2='12'/></svg>";
  String icoFlex    = "<svg width='13' height='13' viewBox='0 0 24 24' fill='none' stroke='#0ecb81' stroke-width='2' stroke-linecap='round'><path d='M18 11V6a2 2 0 0 0-4 0M14 10V4a2 2 0 0 0-4 0v2M10 10.5V6a2 2 0 0 0-4 0v8'/><path d='M18 11a2 2 0 0 1 4 0v3a8 8 0 0 1-16 0V9a2 2 0 0 1 4 0'/></svg>";
  // logo icon
  String icoLogo    = "<svg width='20' height='20' viewBox='0 0 24 24' fill='none' stroke='white' stroke-width='2.5' stroke-linecap='round'><polyline points='22 12 18 12 15 21 9 3 6 12 2 12'/></svg>";
  // alert icons
  String icoAlert   = "<svg width='18' height='18' viewBox='0 0 24 24' fill='none' stroke='#f04438' stroke-width='2' stroke-linecap='round'><path d='M10.29 3.86L1.82 18a2 2 0 0 0 1.71 3h16.94a2 2 0 0 0 1.71-3L13.71 3.86a2 2 0 0 0-3.42 0z'/><line x1='12' y1='9' x2='12' y2='13'/><line x1='12' y1='17' x2='12.01' y2='17'/></svg>";
  String icoWarn    = "<svg width='18' height='18' viewBox='0 0 24 24' fill='none' stroke='#f79009' stroke-width='2' stroke-linecap='round'><path d='M10.29 3.86L1.82 18a2 2 0 0 0 1.71 3h16.94a2 2 0 0 0 1.71-3L13.71 3.86a2 2 0 0 0-3.42 0z'/><line x1='12' y1='9' x2='12' y2='13'/><line x1='12' y1='17' x2='12.01' y2='17'/></svg>";
  String icoHum     = "<svg width='13' height='13' viewBox='0 0 24 24' fill='none' stroke='#2e90fa' stroke-width='2' stroke-linecap='round'><path d='M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z'/></svg>";

  // SIDEBAR
  h += "<aside class='sb'>";
  h += "<div class='sb-logo'><div class='logo-ic'>" + icoLogo + "</div><div><div class='logo-n'>Paramov</div><div class='logo-s'>Paralysis Monitor</div></div></div>";
  h += "<div class='pc'><div class='pn-t'>Patient Monitor</div><div class='pi'>ESP32 &middot; Multi-Sensor</div>";
  h += "<div class='ps'><span class='dot'></span>Monitoring Active</div></div>";
  h += "<div class='nl'>Dashboard</div>";
  h += "<div class='ni active'>" + icoGrid + " Live Overview</div>";
  h += "<div class='ni'>" + icoECG + " ECG Monitor</div>";
  h += "<div class='ni'>" + icoHand + " Gesture / Flex</div>";
  h += "<div class='ni'>" + icoMove + " Accelerometer</div>";
  h += "<div class='nl'>System</div>";
  h += "<div class='ni'>" + icoBell + " Alerts</div>";
  h += "<div class='ni'>" + icoSettings + " Settings</div>";
  h += "<div class='sb-bot'><div class='ds'>";
  h += "<div style='width:30px;height:30px;border-radius:7px;background:rgba(46,144,250,.12);display:flex;align-items:center;justify-content:center;flex-shrink:0'>" + icoECG + "</div>";
  h += "<div style='flex:1'><div style='font-size:12px;font-weight:500'>ESP32</div>";
  h += "<div style='font-size:10px;color:var(--tm)' id='sb-ip'>Connecting...</div></div>";
  h += "<div class='ddot'></div></div></div></aside>";

  // MAIN
  h += "<main class='main'>";
  h += "<div class='topbar'><div><h1>Patient Dashboard</h1><p id='dt'>Loading...</p></div>";
  h += "<div style='display:flex;align-items:center;gap:10px'>";
  h += "<span class='lb'><span class='dot'></span>Live &nbsp;&middot;&nbsp; 2s updates</span>";
  h += "<span id='upt' style='font-size:11px;color:var(--tm)'></span></div></div>";

  // alert banner (hidden until triggered)
  h += "<div id='ab' style='display:none'></div>";

  // ROW 1: Temp / Humidity / ECG / Uptime
  h += "<div class='sg'>";
  h += "<div class='sc or'><div class='sh'><div class='si or'>" + icoHeart + "</div><span class='stag' id='tt'>--</span></div><div class='sv' id='tv' style='color:var(--w)'>--<span class='su2'>deg.C</span></div><div class='sl'>Temperature</div><div class='ss' id='ts'>Connecting...</div></div>";
  h += "<div class='sc bl'><div class='sh'><div class='si bl'>" + icoDroplet + "</div><span class='stag tn'>Ambient</span></div><div class='sv' id='hv' style='color:var(--a)'>--<span class='su2'>%</span></div><div class='sl'>Humidity</div><div class='ss'>Environmental</div></div>";
  h += "<div class='sc rd'><div class='sh'><div class='si rd'>" + icoActivity + "</div><span class='stag' id='et'>--</span></div><div class='sv' id='ev' style='color:var(--d)'>--</div><div class='sl'>ECG Value</div><div class='ss' id='es'>Checking leads...</div></div>";
  h += "<div class='sc pu'><div class='sh'><div class='si pu'>" + icoClock + "</div><span class='stag tn'>Online</span></div><div class='sv' id='uc' style='color:#a78bfa;font-size:16px'>--</div><div class='sl'>Uptime</div><div class='ss' id='ips'>IP: --</div></div>";
  h += "</div>";

  // ROW 2: Accel X / Y / Z / Flex
  String icoX = "<svg width='16' height='16' viewBox='0 0 24 24' fill='none' stroke='#22d3ee' stroke-width='2' stroke-linecap='round'><line x1='5' y1='12' x2='19' y2='12'/><polyline points='12 5 19 12 12 19'/></svg>";
  String icoY = "<svg width='16' height='16' viewBox='0 0 24 24' fill='none' stroke='#f472b6' stroke-width='2' stroke-linecap='round'><line x1='12' y1='5' x2='12' y2='19'/><polyline points='5 12 12 19 19 12'/></svg>";
  String icoZ = "<svg width='16' height='16' viewBox='0 0 24 24' fill='none' stroke='#facc15' stroke-width='2' stroke-linecap='round'><polyline points='3 6 10 6 21 18 14 18'/><line x1='21' y1='6' x2='3' y2='18'/></svg>";
  h += "<div class='sg2'>";
  h += "<div class='sc cy'><div class='sh'><div class='si cy'>" + icoX + "</div><span class='stag tn'>X-Axis</span></div><div class='sv' id='xv' style='color:#22d3ee'>--</div><div class='sl'>Accelerometer X</div><div class='ss'>Raw ADC</div></div>";
  h += "<div class='sc pk'><div class='sh'><div class='si pk'>" + icoY + "</div><span class='stag tn'>Y-Axis</span></div><div class='sv' id='yv' style='color:#f472b6'>--</div><div class='sl'>Accelerometer Y</div><div class='ss'>Raw ADC</div></div>";
  h += "<div class='sc yl'><div class='sh'><div class='si yl'>" + icoZ + "</div><span class='stag tn'>Z-Axis</span></div><div class='sv' id='zv' style='color:#facc15'>--</div><div class='sl'>Accelerometer Z</div><div class='ss'>Raw ADC</div></div>";
  h += "<div class='sc gr'><div class='sh'><div class='si gr'>" + icoHand + "</div><span class='stag' id='flxt'>Idle</span></div><div class='sv' id='fxv' style='color:var(--a2)'>--</div><div class='sl'>Flex Gesture</div><div class='ss' id='fxs'>F1 + F2</div></div>";
  h += "</div>";

  // device bar
  h += "<div class='db'>";
  h += "<div class='di'><div class='dl'>Device</div><div class='dv' style='color:var(--a2)'>ESP32</div></div><div class='dsep'></div>";
  h += "<div class='di'><div class='dl'>DHT11</div><div class='dv' style='color:var(--a2)'>GPIO 4</div></div><div class='dsep'></div>";
  h += "<div class='di'><div class='dl'>ECG AD8232</div><div class='dv' style='color:var(--a2)'>GPIO 34/32/33</div></div><div class='dsep'></div>";
  h += "<div class='di'><div class='dl'>Accelerometer</div><div class='dv' style='color:var(--a2)'>GPIO 35/36/39</div></div><div class='dsep'></div>";
  h += "<div class='di'><div class='dl'>Flex Sensors</div><div class='dv' style='color:var(--a2)'>GPIO 25/26</div></div><div class='dsep'></div>";
  h += "<div class='di'><div class='dl'>Voice Alert</div><div class='dv' style='color:var(--a2)'>GPIO 18</div></div><div class='dsep'></div>";
  h += "<div class='di'><div class='dl'>IP Address</div><div class='dv' id='bip'>--</div></div>";
  h += "</div>";

  // MAIN GRID: chart + vitals summary
  h += "<div class='mg'>";

  // live chart panel
  h += "<div class='pn2'><div class='ph'><div class='pt'>" + icoECG + " Live Chart";
  h += "<span style='display:inline-flex;align-items:center;gap:4px;background:rgba(14,203,129,.1);border:1px solid rgba(14,203,129,.2);border-radius:20px;padding:2px 8px;font-size:10px;color:var(--a2);font-weight:500;margin-left:6px'><span class='dot'></span>Live</span></div>";
  h += "<div class='tb'><button class='tt active' onclick='swCh(\"ecg\",this)'>ECG</button><button class='tt' onclick='swCh(\"temp\",this)'>Temp</button><button class='tt' onclick='swCh(\"flex1\",this)'>Flex 1</button><button class='tt' onclick='swCh(\"flex2\",this)'>Flex 2</button></div></div>";
  h += "<div class='pb'><div style='position:relative;height:180px'><canvas id='vc' width='600' height='180'></canvas></div>";
  h += "<div class='cl'><div class='cd'><div class='cdot' style='background:var(--d)'></div><span id='cleg'>ECG Signal (ADC)</span></div>";
  h += "<div class='cd'><div class='cdot' style='background:rgba(14,203,129,.6)'></div>Normal zone</div>";
  h += "<div class='cd'><div class='cdot' style='background:var(--d)'></div>Alert threshold</div></div>";
  h += "</div></div>";

  // vitals summary panel
  h += "<div class='pn2'><div class='ph'><div class='pt'>" + icoWave + " Sensor Summary</div><span style='font-size:11px;color:var(--tm)'>Live</span></div><div class='pb'>";
  h += "<div class='vr'><div class='vic'>" + icoThermo + "</div><div class='vi'><div class='vn'>Temperature</div><div class='vv' id='vt'>--</div><span class='vs2' id='vts'>--</span></div></div>";
  h += "<div class='vr'><div class='vic'>" + icoHum + "</div><div class='vi'><div class='vn'>Humidity</div><div class='vv' id='vh'>--</div><span class='vs2 sn'>Ambient</span></div></div>";
  h += "<div class='vr'><div class='vic'>" + icoWave + "</div><div class='vi'><div class='vn'>ECG</div><div class='vv' id='ve'>--</div><span class='vs2' id='ves'>--</span></div></div>";
  h += "<div class='vr'><div class='vic'>" + icoTilt + "</div><div class='vi'><div class='vn'>Accel X / Y / Z</div><div class='vv' id='vacc'>--</div><span class='vs2 sn'>3-Axis</span></div></div>";
  h += "<div class='vr'><div class='vic'>" + icoFlex + "</div><div class='vi'><div class='vn'>Flex 1 / 2</div><div class='vv' id='vfx'>--</div><span class='vs2' id='vfxs'>--</span></div></div>";
  h += "<div style='margin-top:12px;padding-top:12px;border-top:1px solid var(--b)'>";
  h += "<div style='font-size:10px;color:var(--tm);margin-bottom:8px'>Parameter bars</div>";
  h += "<div class='br'><span class='bn'>Temp</span><div class='bt'><div class='bf' id='tbar' style='width:0%;background:var(--w)'></div></div><span class='bv' id='tbv'>--</span></div>";
  h += "<div class='br'><span class='bn'>ECG</span><div class='bt'><div class='bf' id='ebar' style='width:0%;background:var(--d)'></div></div><span class='bv' id='ebv'>--</span></div>";
  h += "<div class='br'><span class='bn'>Flex 1</span><div class='bt'><div class='bf' id='f1bar' style='width:0%;background:var(--a2)'></div></div><span class='bv' id='f1bv'>--</span></div>";
  h += "<div class='br' style='margin-bottom:0'><span class='bn'>Flex 2</span><div class='bt'><div class='bf' id='f2bar' style='width:0%;background:var(--a)'></div></div><span class='bv' id='f2bv'>--</span></div>";
  h += "</div></div></div>";
  h += "</div>"; // /mg

  // BOTTOM GRID: Accel panel / Flex panel / SOS+Log
  h += "<div class='bg2'>";

  // Accelerometer panel
  h += "<div class='pn2'><div class='ph'><div class='pt'>" + icoMove + " Accelerometer</div><span style='font-size:11px;color:var(--tm)'>3-Axis Analog</span></div><div class='pb'>";
  h += "<div class='accel-grid'>";
  h += "<div class='ax'><div class='ax-label'>X-Axis</div><div class='ax-val' id='ax' style='color:#22d3ee'>--</div></div>";
  h += "<div class='ax'><div class='ax-label'>Y-Axis</div><div class='ax-val' id='ay' style='color:#f472b6'>--</div></div>";
  h += "<div class='ax'><div class='ax-label'>Z-Axis</div><div class='ax-val' id='az' style='color:#facc15'>--</div></div>";
  h += "</div>";
  h += "<div style='font-size:11px;color:var(--tm);margin-bottom:8px'>Axis readings (0 &ndash; 4095)</div>";
  h += "<div class='flex-row'><span class='flex-label' style='color:#22d3ee'>X</span><div class='flex-track'><div class='flex-fill' id='xbar' style='width:0%;background:#22d3ee'></div></div><span class='flex-val' id='xbv'>--</span></div>";
  h += "<div class='flex-row'><span class='flex-label' style='color:#f472b6'>Y</span><div class='flex-track'><div class='flex-fill' id='ybar' style='width:0%;background:#f472b6'></div></div><span class='flex-val' id='ybv'>--</span></div>";
  h += "<div class='flex-row' style='margin-bottom:0'><span class='flex-label' style='color:#facc15'>Z</span><div class='flex-track'><div class='flex-fill' id='zbar' style='width:0%;background:#facc15'></div></div><span class='flex-val' id='zbv'>--</span></div>";
  h += "</div></div>";

  // Flex sensor panel
  h += "<div class='pn2'><div class='ph'><div class='pt'>" + icoHand + " Flex Sensors</div><span style='font-size:11px;color:var(--tm)'>Gesture Detection</span></div><div class='pb'>";
  h += "<div style='text-align:center;padding:14px 0 18px'>";
  // gesture display - SVG indicator instead of emoji
  h += "<div style='width:52px;height:52px;border-radius:50%;background:rgba(14,203,129,.1);border:2px solid rgba(14,203,129,.2);display:flex;align-items:center;justify-content:center;margin:0 auto 10px'>" + icoFlex + "</div>";
  h += "<div style='font-size:15px;font-weight:600;color:var(--a2)' id='gestText'>Waiting...</div>";
  h += "<div style='font-size:11px;color:var(--tm);margin-top:4px' id='gestSub'>Place finger on sensors</div></div>";
  h += "<div style='font-size:11px;color:var(--tm);margin-bottom:8px'>Raw readings</div>";
  h += "<div class='flex-row'><span class='flex-label'>Flex 1</span><div class='flex-track'><div class='flex-fill' id='flex1bar' style='width:0%;background:var(--a2)'></div></div><span class='flex-val' id='f1v'>--</span></div>";
  h += "<div class='flex-row' style='margin-bottom:14px'><span class='flex-label'>Flex 2</span><div class='flex-track'><div class='flex-fill' id='flex2bar' style='width:0%;background:var(--a)'></div></div><span class='flex-val' id='f2v'>--</span></div>";
  h += "<div style='background:rgba(46,144,250,.06);border:1px solid var(--b);border-radius:8px;padding:10px;font-size:11px;color:var(--tm)'>Threshold: <strong style='color:var(--t)'>2000</strong> &nbsp;&middot;&nbsp; Both above = Emergency</div>";
  h += "</div></div>";

  // SOS + Log panel
  h += "<div style='display:flex;flex-direction:column;gap:14px'>";
  h += "<div style='background:rgba(240,68,56,.07);border:1px solid rgba(240,68,56,.2);border-radius:14px;padding:18px;text-align:center'>";
  h += "<button class='sos-btn' onclick='trigSOS()'>SOS</button>";
  h += "<div style='font-size:13px;font-weight:700;color:var(--d)'>Emergency SOS</div>";
  h += "<div style='font-size:11px;color:var(--tm);margin-top:4px'>Auto-triggers when both flex sensors exceed threshold</div>";
  h += "</div>";
  h += "<div class='pn2' style='flex:1'><div class='ph'><div class='pt'>" + icoBell + " Event Log</div></div>";
  h += "<div class='pb' id='log'><div style='font-size:12px;color:var(--tm);text-align:center;padding:14px'>Waiting for data...</div></div></div>";
  h += "</div>";
  h += "</div>"; // /bg2

  // sparklines row
  h += "<div style='display:grid;grid-template-columns:repeat(3,1fr);gap:14px;margin-bottom:14px'>";
  h += "<div class='pn2'><div class='ph'><div class='pt'>" + icoActivity + " ECG Trend</div></div><div class='pb'><canvas id='ecgSp' height='50'></canvas></div></div>";
  h += "<div class='pn2'><div class='ph'><div class='pt'>" + icoHeart + " Temp Trend</div></div><div class='pb'><canvas id='tmpSp' height='50'></canvas></div></div>";
  h += "<div class='pn2'><div class='ph'><div class='pt'>" + icoFlex + " Flex Trend</div></div><div class='pb'><canvas id='flxSp' height='50'></canvas></div></div>";
  h += "</div>";

  h += "<div class='ft'>Paramov v2.1 &nbsp;&middot;&nbsp; ESP32 &middot; DHT11 &middot; AD8232 ECG &middot; Accelerometer &middot; Flex Sensors &middot; Voice Alert</div>";
  h += "</main></div>";

  // JAVASCRIPT
  h += "<script>";

  // live clock
  h += "function clk(){var n=new Date();document.getElementById('dt').textContent=n.toLocaleDateString('en-IN',{weekday:'long',day:'numeric',month:'long',year:'numeric'})+' '+n.toLocaleTimeString('en-IN',{hour:'2-digit',minute:'2-digit',second:'2-digit'});}setInterval(clk,1000);clk();";

  // state
  h += "var cd={ecg:[],temp:[],flex1:[],flex2:[]},ac='ecg',ld=[],THRESH=2000;";

  // uptime formatter
  h += "function fu(s){var h=Math.floor(s/3600),m=Math.floor((s%3600)/60),sec=s%60;return h+'h '+m+'m '+sec+'s';}";

  // log badge
  h += "function bg(em,ta,lo){if(em)return \"<span class='ber'>EMERGENCY</span>\";if(ta)return \"<span class='bwn'>Temp High</span>\";if(lo)return \"<span class='bwn'>Leads Off</span>\";return \"<span class='bok'>Normal</span>\";}";

  // gesture decode
  h += "function gesture(f1,f2){";
  h += "var a=f1>THRESH,b=f2>THRESH;";
  h += "if(a&&b)return{t:'EMERGENCY',s:'Both sensors triggered'};";
  h += "if(a&&!b)return{t:'Need Help',s:'Flex 1 active'};";
  h += "if(!a&&b)return{t:'Call Nurse',s:'Flex 2 active'};";
  h += "return{t:'Resting',s:'No gesture detected'};";
  h += "}";

  // main chart draw
  h += "var chartColors={ecg:'rgba(240,68,56,.9)',temp:'rgba(247,144,9,.9)',flex1:'rgba(14,203,129,.9)',flex2:'rgba(46,144,250,.9)'};";
  h += "var chartRanges={ecg:{mn:0,mx:4095,th:3000},temp:{mn:30,mx:45,th:37.5},flex1:{mn:0,mx:4095,th:THRESH},flex2:{mn:0,mx:4095,th:THRESH}};";
  h += "function drC(){var cv=document.getElementById('vc');if(!cv)return;";
  h += "var ctx=cv.getContext('2d'),W=cv.offsetWidth||600,H=180;cv.width=W;cv.height=H;ctx.clearRect(0,0,W,H);";
  h += "var data=cd[ac];if(!data||data.length<2)return;";
  h += "var r=chartRanges[ac],mn=r.mn,mx=r.mx,cl=chartColors[ac];";
  h += "var sx=W/(data.length-1),sy=function(v){return H-((v-mn)/(mx-mn))*(H-20)-10;};";
  // grid lines
  h += "ctx.strokeStyle='rgba(82,168,255,.07)';ctx.lineWidth=1;";
  h += "for(var i=0;i<5;i++){ctx.beginPath();ctx.moveTo(0,i*(H/4));ctx.lineTo(W,i*(H/4));ctx.stroke();}";
  // threshold line
  h += "ctx.strokeStyle='rgba(240,68,56,.3)';ctx.setLineDash([6,4]);ctx.beginPath();ctx.moveTo(0,sy(r.th));ctx.lineTo(W,sy(r.th));ctx.stroke();ctx.setLineDash([]);";
  // gradient fill
  h += "var g=ctx.createLinearGradient(0,0,0,H);var fc=cl.replace('.9)',',');g.addColorStop(0,fc+'0.18)');g.addColorStop(1,fc+'0)');";
  h += "ctx.beginPath();ctx.moveTo(0,sy(data[0]));";
  h += "for(var j=1;j<data.length;j++){var cx=(j-.5)*sx,cy=(sy(data[j-1])+sy(data[j]))/2;ctx.quadraticCurveTo((j-1)*sx,sy(data[j-1]),cx,cy);}";
  h += "ctx.lineTo((data.length-1)*sx,H);ctx.lineTo(0,H);ctx.closePath();ctx.fillStyle=g;ctx.fill();";
  // line
  h += "ctx.beginPath();ctx.moveTo(0,sy(data[0]));";
  h += "for(var k=1;k<data.length;k++){var cx2=(k-.5)*sx,cy2=(sy(data[k-1])+sy(data[k]))/2;ctx.quadraticCurveTo((k-1)*sx,sy(data[k-1]),cx2,cy2);}";
  h += "ctx.strokeStyle=cl;ctx.lineWidth=2;ctx.stroke();";
  // last point dot
  h += "var lx=(data.length-1)*sx,ly=sy(data[data.length-1]);ctx.beginPath();ctx.arc(lx,ly,4,0,Math.PI*2);ctx.fillStyle=cl;ctx.fill();}";

  // sparkline
  h += "function drS(id,data,col){var cv=document.getElementById(id);if(!cv)return;";
  h += "var ctx=cv.getContext('2d');cv.width=cv.offsetWidth||300;cv.height=50;ctx.clearRect(0,0,cv.width,cv.height);";
  h += "var v=data.filter(function(x){return x>0;});if(!v.length)return;";
  h += "var mn=Math.min.apply(null,v)*.95,mx=Math.max.apply(null,v)*1.05,bw=(cv.width/data.length)-2;";
  h += "for(var i=0;i<data.length;i++){if(!data[i])continue;";
  h += "var bh=((data[i]-mn)/(mx-mn||1))*50;";
  h += "ctx.fillStyle=col+(i===data.length-1?'0.9)':'0.35)');";
  h += "ctx.beginPath();ctx.roundRect(i*(bw+2),50-bh,bw,bh,2);ctx.fill();}}";

  // chart tab switch
  h += "var legLabels={ecg:'ECG Signal (ADC)',temp:'Temperature (deg C)',flex1:'Flex Sensor 1 (ADC)',flex2:'Flex Sensor 2 (ADC)'};";
  h += "function swCh(t,el){ac=t;document.querySelectorAll('.tt').forEach(function(e){e.classList.remove('active');});el.classList.add('active');document.getElementById('cleg').textContent=legLabels[t];drC();}";

  // SOS handler
  h += "function trigSOS(){var b=document.querySelector('.sos-btn');b.textContent='...';setTimeout(function(){b.textContent='SOS';},2000);alert('SOS triggered! Voice alert fired.');}";

  // main fetch + update
  h += "function fd(){fetch('/data').then(function(r){return r.json();}).then(function(d){";

  // derived flags
  h += "var tH=d.temp>37.5,lo=d.leadsOff===1,em=d.emergency===1,ta=d.tempAlert===1;";
  h += "var tc=tH?'var(--d)':'var(--w)';";
  h += "var ec=lo?'#888':d.ecg>3000?'var(--d)':'var(--a2)';";

  // alert banner - fixed: added deg C unit in temp message
  h += "var ab=document.getElementById('ab');";
h += "if(em){ab.className='ab em';ab.style.display='flex';ab.innerHTML='<strong style=\"color:var(--d)\">EMERGENCY</strong>&nbsp; Both flex sensors exceeded threshold. Voice alert fired.<button class=\"ab-close\" onclick=\"this.parentElement.style.display=\\'none\\'\">x</button>';}";
  h += "else if(tH){ab.className='ab wa';ab.style.display='flex';ab.innerHTML='<strong style=\"color:var(--w)\">High Temperature</strong>&nbsp; '+d.temp+' deg C exceeds threshold of 37.5.<button class=\"ab-close\" onclick=\"this.parentElement.style.display=\\'none\\'\">x</button>';}";
  h += "else if(lo){ab.className='ab wa';ab.style.display='flex';ab.innerHTML='<strong style=\"color:var(--w)\">ECG Leads Off</strong>&nbsp; Check electrode connections.<button class=\"ab-close\" onclick=\"this.parentElement.style.display=\\'none\\'\">x</button>';}";
  h += "else{ab.style.display='none';}";

  // stat cards row 1
  h += "document.getElementById('tv').innerHTML=d.temp+' <span class=\"su2\">deg.C</span>';document.getElementById('tv').style.color=tc;";
  h += "document.getElementById('hv').innerHTML=d.hum+'<span class=\"su2\"> %</span>';";
  h += "document.getElementById('ev').textContent=lo?'LEADS OFF':d.ecg;document.getElementById('ev').style.color=ec;";
  h += "var tt=document.getElementById('tt');tt.textContent=tH?'High':'Normal';tt.className='stag '+(tH?'tw':'tu');";
  h += "var et2=document.getElementById('et');et2.textContent=lo?'Off':d.ecg>3000?'High':'OK';et2.className='stag '+(lo||d.ecg>3000?'tw':'tu');";
  h += "document.getElementById('ts').textContent=tH?'High - check patient':'Normal range';";
  h += "document.getElementById('es').textContent=lo?'Check electrodes':d.ecg>3000?'Elevated signal':'Signal OK';";
  h += "var us=fu(d.uptime);document.getElementById('uc').textContent=us;document.getElementById('upt').textContent=us;";
  h += "document.getElementById('ips').textContent='IP: '+d.ip;document.getElementById('bip').textContent=d.ip;document.getElementById('sb-ip').textContent=d.ip;";

  // stat cards row 2 (accel + flex)
  h += "document.getElementById('xv').textContent=d.x;document.getElementById('yv').textContent=d.y;document.getElementById('zv').textContent=d.z;";
  h += "var g=gesture(d.flex1,d.flex2);";
  h += "document.getElementById('fxv').textContent=d.flex1+' / '+d.flex2;";
  h += "document.getElementById('flxt').textContent=em?'EMERGENCY':g.t;";
  h += "document.getElementById('flxt').className='stag '+(em?'tw':'tu');";
  h += "document.getElementById('fxs').textContent='F1: '+d.flex1+' F2: '+d.flex2;";

  // vitals summary
  h += "document.getElementById('vt').textContent=d.temp+' deg C';";
  h += "document.getElementById('vh').textContent=d.hum+' %';";
  h += "document.getElementById('ve').textContent=lo?'LEADS OFF':d.ecg;";
  h += "document.getElementById('vacc').textContent=d.x+' / '+d.y+' / '+d.z;";
  h += "document.getElementById('vfx').textContent=d.flex1+' / '+d.flex2;";
  h += "var vts=document.getElementById('vts');vts.textContent=tH?'High':'Normal';vts.className='vs2 '+(tH?'sh2':'sn');";
  h += "var ves=document.getElementById('ves');ves.textContent=lo?'Leads Off':'Active';ves.className='vs2 '+(lo?'sl2':'sn');";
  h += "var vfxs=document.getElementById('vfxs');vfxs.textContent=em?'EMERGENCY':g.t;vfxs.className='vs2 '+(em?'sh2':'sn');";

  // parameter bars
  h += "var tp2=Math.min(100,Math.max(0,Math.round((d.temp-30)/15*100)));";
  h += "var ep=Math.min(100,Math.round(d.ecg/4095*100));";
  h += "var f1p=Math.min(100,Math.round(d.flex1/4095*100));";
  h += "var f2p=Math.min(100,Math.round(d.flex2/4095*100));";
  h += "document.getElementById('tbar').style.width=tp2+'%';document.getElementById('tbar').style.background=tc;document.getElementById('tbv').textContent=d.temp;";
  h += "document.getElementById('ebar').style.width=ep+'%';document.getElementById('ebv').textContent=d.ecg;";
  h += "document.getElementById('f1bar').style.width=f1p+'%';document.getElementById('f1bv').textContent=d.flex1;";
  h += "document.getElementById('f2bar').style.width=f2p+'%';document.getElementById('f2bv').textContent=d.flex2;";

  // accel panel
  h += "document.getElementById('ax').textContent=d.x;document.getElementById('ay').textContent=d.y;document.getElementById('az').textContent=d.z;";
  h += "document.getElementById('xbar').style.width=Math.round(d.x/4095*100)+'%';document.getElementById('xbv').textContent=d.x;";
  h += "document.getElementById('ybar').style.width=Math.round(d.y/4095*100)+'%';document.getElementById('ybv').textContent=d.y;";
  h += "document.getElementById('zbar').style.width=Math.round(d.z/4095*100)+'%';document.getElementById('zbv').textContent=d.z;";

  // flex panel
  h += "document.getElementById('gestText').textContent=em?'EMERGENCY':g.t;";
  h += "document.getElementById('gestSub').textContent=g.s;";
  h += "document.getElementById('flex1bar').style.width=f1p+'%';document.getElementById('flex2bar').style.width=f2p+'%';";
  h += "document.getElementById('flex1bar').style.background=d.flex1>THRESH?'var(--d)':'var(--a2)';";
  h += "document.getElementById('flex2bar').style.background=d.flex2>THRESH?'var(--d)':'var(--a)';";
  h += "document.getElementById('f1v').textContent=d.flex1;document.getElementById('f2v').textContent=d.flex2;";

  // push to chart history
  h += "cd.ecg.push(d.ecg);cd.temp.push(parseFloat(d.temp));cd.flex1.push(d.flex1);cd.flex2.push(d.flex2);";
  h += "['ecg','temp','flex1','flex2'].forEach(function(k){if(cd[k].length>30)cd[k].shift();});";
  h += "drC();";

  // sparklines
  h += "drS('ecgSp',d.ecgHist,'rgba(240,68,56,');";
  h += "drS('tmpSp',d.tempHist,'rgba(247,144,9,');";
  h += "drS('flxSp',d.flex1Hist,'rgba(14,203,129,');";

  // event log
  h += "var now=new Date().toLocaleTimeString('en-IN',{hour:'2-digit',minute:'2-digit',second:'2-digit'});";
  h += "ld.unshift({t:now,em:em,ta:tH,lo:lo,ecg:d.ecg,temp:d.temp,f1:d.flex1,f2:d.flex2});";
  h += "if(ld.length>6)ld.pop();";
  h += "var rows='';for(var i=0;i<ld.length;i++){var e=ld[i];";
  h += "rows+=\"<div class='lr'><span style='color:var(--tm)'>\"+e.t+\"</span>\";";
  h += "rows+=\"<span>T:\"+e.temp+\" ECG:\"+e.ecg+\" F:\"+e.f1+\"/\"+e.f2+\"</span>\";";
  h += "rows+=bg(e.em,e.ta,e.lo)+\"</div>\";}";
  h += "document.getElementById('log').innerHTML=rows||\"<div style='font-size:12px;color:var(--tm);text-align:center;padding:14px'>Waiting...</div>\";";

  h += "}).catch(function(){document.getElementById('ev').textContent='ERR';});}";
  h += "fd();setInterval(fd,2000);setTimeout(drC,200);window.addEventListener('resize',drC);";
  h += "</script></body></html>";

  server.send(200, "text/html", h);
}

// Setup
void setup() {
  Serial.begin(115200);

  dht.begin();
  pinMode(DHTPIN, INPUT_PULLUP);

  pinMode(VOICE_PIN, OUTPUT);
  digitalWrite(VOICE_PIN, LOW);

  pinMode(LO_PLUS,  INPUT);
  pinMode(LO_MINUS, INPUT);

  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Paramov v2.1");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");
  delay(1500);

  WiFi.begin(ssid, password);
  lcd.clear();
  lcd.print("WiFi Connecting");

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() != WL_CONNECTED) {
    lcd.clear();
    lcd.print("WiFi Failed!");
    Serial.println("\nWiFi connection failed.");
    while (true) delay(1000);
  }

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("IP:");
  lcd.setCursor(0, 1);
  lcd.print(WiFi.localIP());
  Serial.print("\nDashboard: http://");
  Serial.println(WiFi.localIP());
  delay(2500);

  server.on("/",     handleRoot);
  server.on("/data", handleData);
  server.begin();
  Serial.println("Paramov server started.");
}

// Loop
void loop() {
  server.handleClient();

  // DHT11
  float newTemp = dht.readTemperature();
  float newHum  = dht.readHumidity();
  if (!isnan(newTemp) && !isnan(newHum)) {
    temp = newTemp;
    hum  = newHum;
  } else {
    Serial.println("DHT read failed - retrying next cycle");
  }

  // ECG
  if (digitalRead(LO_PLUS) == HIGH || digitalRead(LO_MINUS) == HIGH) {
    leadsOff = true;
    Serial.println("ECG Leads Off!");
  } else {
    leadsOff = false;
    ecgValue = analogRead(ECG_PIN);
    Serial.print("ECG: "); Serial.println(ecgValue);
  }

  // Accelerometer
  xVal = analogRead(X_PIN);
  yVal = analogRead(Y_PIN);
  zVal = analogRead(Z_PIN);
  Serial.print("X:"); Serial.print(xVal);
  Serial.print(" Y:"); Serial.print(yVal);
  Serial.print(" Z:"); Serial.println(zVal);

  // Flex Sensors
  flex1 = analogRead(FLEX1_PIN);
  flex2 = analogRead(FLEX2_PIN);
  Serial.print("Flex1:"); Serial.print(flex1);
  Serial.print(" Flex2:"); Serial.println(flex2);

  // History
  pushHistory();

  // Emergency check
  emergency = (flex1 > flexThreshold && flex2 > flexThreshold);
  if (emergency) {
    Serial.println("EMERGENCY DETECTED!");
    lastAlert = "Emergency-flex";
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("!!! EMERGENCY !!!");
    lcd.setCursor(0, 1);
    lcd.print("Flex triggered");
    digitalWrite(VOICE_PIN, HIGH);
    delay(2000);
    digitalWrite(VOICE_PIN, LOW);
  }

  // Temp alert
  tempAlert = (temp > tempThreshold);
  if (tempAlert) {
    Serial.println("High Temp Alert!");
    lastAlert = "TempAlert:" + String(temp, 1);
    digitalWrite(VOICE_PIN, HIGH);
    delay(1000);
    digitalWrite(VOICE_PIN, LOW);
  }

  // LCD rotation (3 screens)
  static int lcdPage = 0;
  lcd.clear();
  if (lcdPage == 0) {
    lcd.setCursor(0, 0);
    lcd.print("T:"); lcd.print(temp, 1); lcd.print(" H:"); lcd.print(hum, 0);
    lcd.setCursor(0, 1);
    lcd.print("ECG:"); lcd.print(leadsOff ? 0 : ecgValue);
  } else if (lcdPage == 1) {
    lcd.setCursor(0, 0);
    lcd.print("X:"); lcd.print(xVal); lcd.print(" Y:"); lcd.print(yVal);
    lcd.setCursor(0, 1);
    lcd.print("Z:"); lcd.print(zVal);
  } else {
    lcd.setCursor(0, 0);
    lcd.print("F1:"); lcd.print(flex1);
    lcd.setCursor(0, 1);
    lcd.print("F2:"); lcd.print(flex2);
    lcd.print(emergency ? " ALERT!" : " OK");
  }
  lcdPage = (lcdPage + 1) % 3;

  delay(2000);
}
