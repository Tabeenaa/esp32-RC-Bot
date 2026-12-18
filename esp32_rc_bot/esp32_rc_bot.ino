/*
  ============================================================
   ESP32 RC Bot - Internet Keyboard Controller (With Failsafe)
   Motor Driver: L298N
   Control: WebSocket over WiFi (LAN or Hotspot)
  ============================================================
*/

#include <WiFi.h>
#include <WebServer.h>
#include "esp_wpa2.h"

// ── WiFi Credentials (PEAP / WPA2-Enterprise) ───────────────
const char* ssid         = "GUEST_SECURED";   // ← WiFi network name
const char* eap_identity = "25ME6gcfg1R02";        // ← your login username
const char* eap_username = "25ME61Rnbch02";        // ← same as identity
const char* eap_password = "12345678";        // ← your login password

// ── L298N Motor Driver Pins ──────────────────────────────────
#define LEFT_IN1  26
#define LEFT_IN2  27
#define LEFT_ENA  14

#define RIGHT_IN3 25
#define RIGHT_IN4 33
#define RIGHT_ENB 32

// ── PWM Config ───────────────────────────────────────────────
#define PWM_FREQ   1000
#define PWM_RES    8
int currentSpeed = 200; // ← Dynamic Speed Configuration (Default: Sport - 200)

// ── Safety Failsafe Variables ───────────────────────────────
unsigned long lastCmdTime = 0;       // Stores the timestamp of the last received command
const unsigned long TIMEOUT_MS = 400; // Stop if no packet is received for 400 milliseconds
bool motorsRunning = false;          // Tracks if the bot is actively moving

WebServer server(80);

void motorLeft(int dir, int spd) {
  if (dir == 1)       { digitalWrite(LEFT_IN1, HIGH); digitalWrite(LEFT_IN2, LOW);  }
  else if (dir == -1) { digitalWrite(LEFT_IN1, LOW);  digitalWrite(LEFT_IN2, HIGH); }
  else                { digitalWrite(LEFT_IN1, LOW);  digitalWrite(LEFT_IN2, LOW);  }
  ledcWrite(LEFT_ENA, spd);
}

void motorRight(int dir, int spd) {
  if (dir == 1)       { digitalWrite(RIGHT_IN3, HIGH); digitalWrite(RIGHT_IN4, LOW);  }
  else if (dir == -1) { digitalWrite(RIGHT_IN3, LOW);  digitalWrite(RIGHT_IN4, HIGH); }
  else                { digitalWrite(RIGHT_IN3, LOW);  digitalWrite(RIGHT_IN4, LOW);  }
  ledcWrite(RIGHT_ENB, spd);
}

void stopAll() {
  motorLeft(0, 0);
  motorRight(0, 0);
}

void handleCommand() {
  // Check if it's a Speed adjustment command
  if (server.hasArg("spd")) {
    int targetSpeed = server.arg("spd").toInt();
    if (targetSpeed == 100 || targetSpeed == 150 || targetSpeed == 200 || targetSpeed == 250) {
      currentSpeed = targetSpeed;
    }
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.send(200, "text/plain", "SPD_OK");
    return;
  }

  if (!server.hasArg("cmd")) { server.send(400, "text/plain", "Missing cmd"); return; }
  String cmd = server.arg("cmd");

  if      (cmd == "F")  { motorLeft( 1, currentSpeed); motorRight(0, 0);      }
  else if (cmd == "B")  { motorLeft(-1, currentSpeed); motorRight(0, 0);      }
  else if (cmd == "L")  { motorLeft(0, 0);      motorRight(-1, currentSpeed); }
  else if (cmd == "R")  { motorLeft(0, 0);      motorRight( 1, currentSpeed); }
  else if (cmd == "FR") { motorLeft( 1, currentSpeed); motorRight( 1, currentSpeed); }
  else if (cmd == "FL") { motorLeft( 1, currentSpeed); motorRight(-1, currentSpeed); }
  else if (cmd == "BR") { motorLeft(-1, currentSpeed); motorRight( 1, currentSpeed); }
  else if (cmd == "BL") { motorLeft(-1, currentSpeed); motorRight(-1, currentSpeed); }
  else if (cmd == "S")  { stopAll(); }

  // Update tracking state for safety watchdog
  if (cmd == "S") {
    motorsRunning = false;
  } else {
    motorsRunning = true;
    lastCmdTime = millis(); // Refresh safety timer
  }

  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "text/plain", "OK:" + cmd);
}

void handleRoot() {
  String html = R"rawhtml(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 RC Bot Controller</title>
<style>
  @import url('https://fonts.googleapis.com/css2?family=Orbitron:wght@400;700;900&family=Inter:wght@300;400;600&display=swap');
  *{margin:0;padding:0;box-sizing:border-box}
  body{background:#0a0a0f;color:#fff;font-family:'Inter',sans-serif;min-height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;overflow:hidden}
  body::before{content:'';position:fixed;inset:0;background:radial-gradient(ellipse at 20% 50%,rgba(0,255,136,.08) 0%,transparent 60%),radial-gradient(ellipse at 80% 20%,rgba(0,170,255,.08) 0%,transparent 60%);pointer-events:none}
  h1{font-family:'Orbitron',monospace;font-size:2rem;font-weight:900;background:linear-gradient(135deg,#00ff88,#00aaff);-webkit-background-clip:text;-webkit-text-fill-color:transparent;margin-bottom:.5rem;letter-spacing:.15em}
  .subtitle{color:#555;font-size:.85rem;margin-bottom:2.5rem;letter-spacing:.1em}
  .status-bar{display:flex;align-items:center;gap:.5rem;margin-bottom:2rem;padding:.5rem 1.2rem;background:rgba(255,255,255,.04);border:1px solid rgba(255,255,255,.1);border-radius:99px;font-size:.8rem}
  .dot{width:8px;height:8px;border-radius:50%;background:#00ff88;animation:pulse 1.5s infinite}
  @keyframes pulse{0%,100%{opacity:1;transform:scale(1)}50%{opacity:.4;transform:scale(.8)}}
  #cmd-label{font-family:'Orbitron',monospace;font-size:1rem;color:#00ff88;min-width:80px;text-align:center}
  
  /* ── Speed Control Styles ── */
  .speed-container{display:flex;gap:8px;margin-bottom:2rem}
  .btn-speed{padding:.5rem 1rem;font-size:.7rem;font-family:'Orbitron',sans-serif;font-weight:700;border:1px solid rgba(255,255,255,.12);background:rgba(255,255,255,.05);color:#666;border-radius:10px;cursor:pointer;transition:all .15s;user-select:none;-webkit-user-select:none}
  .btn-speed:hover{border-color:rgba(0,170,255,.5);color:#fff}
  .btn-speed.active{background:rgba(0,170,255,.2);border-color:#00aaff;color:#00aaff;box-shadow:0 0 15px rgba(0,170,255,.3)}

  .grid{display:grid;grid-template-columns:repeat(3,80px);grid-template-rows:repeat(3,80px);gap:10px;margin-bottom:2rem}
  .btn{width:80px;height:80px;border-radius:16px;border:2px solid rgba(255,255,255,.12);background:rgba(255,255,255,.05);color:#fff;font-size:1.6rem;cursor:pointer;display:flex;align-items:center;justify-content:center;transition:all .15s;user-select:none;-webkit-user-select:none}
  .btn:hover{border-color:rgba(0,255,136,.5);background:rgba(0,255,136,.08);transform:scale(1.04)}
  .btn.active{background:rgba(0,255,136,.25);border-color:#00ff88;box-shadow:0 0 20px rgba(0,255,136,.4);transform:scale(.97)}
  .btn.empty{pointer-events:none;background:transparent;border-color:transparent}
  .key-hint{font-size:.65rem;color:#444;margin-top:.3rem;text-align:center}
  .key-hint span{background:rgba(255,255,255,.07);border:1px solid rgba(255,255,255,.1);border-radius:4px;padding:1px 5px;font-family:monospace}
  .info{margin-top:1rem;font-size:.75rem;color:#333;text-align:center;line-height:1.8}
</style>
</head>
<body>
<h1>RC BOT CTRL</h1>
<p class="subtitle">ESP32 · INTERNET CONTROL · KEYBOARD</p>
<div class="status-bar"><div class="dot"></div><span>Connected — use keyboard or tap buttons</span></div>
<div style="margin-bottom:1rem;font-family:'Orbitron',monospace;font-size:.75rem;color:#555">COMMAND: <span id="cmd-label">STOP</span></div>

<div style="margin-bottom:.5rem;font-family:'Orbitron',monospace;font-size:.75rem;color:#555">SPEED CONFIG</div>
<div class="speed-container">
  <button class="btn-speed" id="spd-100" onclick="setSpeed(100)">ECONOMY</button>
  <button class="btn-speed" id="spd-150" onclick="setSpeed(150)">STANDARD</button>
  <button class="btn-speed active" id="spd-200" onclick="setSpeed(200)">SPORT</button>
  <button class="btn-speed" id="spd-250" onclick="setSpeed(250)">EXTREME</button>
</div>

<div class="grid">
  <div class="btn empty"></div>
  <div class="btn" id="btn-F" ontouchstart="pressKey('F')" ontouchend="releaseKey('F')">▲</div>
  <div class="btn empty"></div>
  <div class="btn" id="btn-L" ontouchstart="pressKey('L')" ontouchend="releaseKey('L')">◀</div>
  <div class="btn" id="btn-S" onclick="send('S')">■</div>
  <div class="btn" id="btn-R" ontouchstart="pressKey('R')" ontouchend="releaseKey('R')">▶</div>
  <div class="btn empty"></div>
  <div class="btn" id="btn-B" ontouchstart="pressKey('B')" ontouchend="releaseKey('B')">▼</div>
  <div class="btn empty"></div>
</div>

<div class="key-hint">
  <span>W</span> Forward &nbsp; <span>S</span> Backward &nbsp; <span>A</span> Left &nbsp; <span>D</span> Right &nbsp; <span>Space</span> Stop
</div>
<div class="info">Arrow keys also work · Hold multiple keys for diagonal movement · Release to stop</div>

<script>
const keyMap={ArrowUp:'F',ArrowDown:'B',ArrowLeft:'L',ArrowRight:'R',w:'F',s:'B',a:'L',d:'R',W:'F',S:'B',A:'L',D:'R',' ':'S'};
const labels={F:'FORWARD',B:'BACKWARD',L:'LEFT',R// Right mapping correction
: 'RIGHT',FR:'FWD+RIGHT',FL:'FWD+LEFT',BR:'BWD+RIGHT',BL:'BWD+LEFT',S:'STOP'};

const held = new Set();
let last = '';
let heartbeat = null; // Stores network heartbeat interval

function getCmd() {
  const hasFwd  = held.has('F');
  const hasBwd  = held.has('B');
  const hasLeft = held.has('L');
  const hasRight= held.has('R');

  if (hasFwd  && hasRight) return 'FR';
  if (hasFwd  && hasLeft)  return 'FL';
  if (hasBwd  && hasRight) return 'BR';
  if (hasBwd  && hasLeft)  return 'BL';
  if (hasFwd)  return 'F';
  if (hasBwd)  return 'B';
  if (hasLeft) return 'L';
  if (hasRight)return 'R';
  return 'S';
}

function send(cmd) {
  if (cmd === last) return;
  last = cmd;
  document.getElementById('cmd-label').textContent = labels[cmd] || cmd;
  ['F','B','L','R','S'].forEach(c => {
    const el = document.getElementById('btn-' + c);
    if (el) el.classList.toggle('active',
      cmd === c ||
      (cmd === 'FR' && (c === 'F' || c === 'R')) ||
      (cmd === 'FL' && (c === 'F' || c === 'L')) ||
      (cmd === 'BR' && (c === 'B' || c === 'R')) ||
      (cmd === 'BL' && (c === 'B' || c === 'L'))
    );
  });

  // Manage Heartbeat Stream
  clearInterval(heartbeat);
  if (cmd !== 'S') {
    // Repeatedly ping the active direction command every 150ms to keep the ESP alive
    heartbeat = setInterval(() => {
      fetch('/cmd?cmd=' + last).catch(() => {});
    }, 150);
  }

  fetch('/cmd?cmd=' + cmd).catch(() => {});
}

// ── Speed Change Control Logic ──
function setSpeed(val) {
  [100, 150, 200, 250].forEach(v => {
    const el = document.getElementById('spd-' + v);
    if (el) el.classList.toggle('active', v === val);
  });
  fetch('/cmd?spd=' + val).catch(() => {});
}

function pressKey(k)  { held.add(k);   send(getCmd()); }
function releaseKey(k){ held.delete(k); send(getCmd()); }

document.addEventListener('keydown', e => {
  if (e.repeat) return;
  const k = keyMap[e.key];
  if (!k) return;
  e.preventDefault();
  if (k === 'S') { held.clear(); send('S'); return; }
  held.add(k);
  send(getCmd());
});

document.addEventListener('keyup', e => {
  const k = keyMap[e.key];
  if (!k || k === 'S') return;
  held.delete(k);
  send(getCmd());
});
</script>
</body>
</html>
)rawhtml";
  server.send(200, "text/html", html);
}

void setup() {
  Serial.begin(115200);

  pinMode(LEFT_IN1,  OUTPUT); pinMode(LEFT_IN2,  OUTPUT);
  pinMode(RIGHT_IN3, OUTPUT); pinMode(RIGHT_IN4, OUTPUT);

  ledcAttach(LEFT_ENA,  PWM_FREQ, PWM_RES);
  ledcAttach(RIGHT_ENB, PWM_FREQ, PWM_RES);

  stopAll();

  // WPA2 Enterprise (PEAP) WiFi connect
  WiFi.disconnect(true);
  WiFi.mode(WIFI_STA);
  esp_wifi_sta_wpa2_ent_set_identity((uint8_t *)eap_identity, strlen(eap_identity));
  esp_wifi_sta_wpa2_ent_set_username((uint8_t *)eap_username, strlen(eap_username));
  esp_wifi_sta_wpa2_ent_set_password((uint8_t *)eap_password, strlen(eap_password));
  esp_wifi_sta_wpa2_ent_enable();
  WiFi.begin(ssid);

  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nConnected!");
  Serial.print("Open this URL on any device: http://");
  Serial.println(WiFi.localIP());

  server.on("/",    handleRoot);
  server.on("/cmd", handleCommand);
  server.begin();
}

void loop() {
  server.handleClient();

  // Failsafe 1: Complete Wi-Fi Disconnection Watchdog
  if (WiFi.status() != WL_CONNECTED && motorsRunning) {
    stopAll();
    motorsRunning = false;
    Serial.println("SAFETY TRIPPED: Wi-Fi Disconnected!");
  }

  // Failsafe 2: High Latency / Laggy Connection Watchdog
  if (motorsRunning && (millis() - lastCmdTime > TIMEOUT_MS)) {
    stopAll();
    motorsRunning = false;
    Serial.println("SAFETY TRIPPED: Network Packets Dropped (Timeout)!");
  }
}