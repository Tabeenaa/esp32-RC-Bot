# ESP32 RC Bot (WiFi / WPA2-Enterprise)

An ESP32-based RC bot controlled over WiFi using an **L298N motor driver** and a browser-based keyboard/touch interface served directly from the ESP32.

Both sketches in this repository are configured to connect to a **WPA2-Enterprise (PEAP)** WiFi network using `esp_wpa2.h` and expose an HTTP `WebServer` on port `80`.

---

## Project Structure

```text
RC_Bot_ESP32/
├── esp32_rc_bot/
│   └── esp32_rc_bot.ino    # Enhanced version (dynamic speed + failsafe watchdogs)
└── rc_with_peap/
    └── rc_with_peap.ino    # Baseline version (fixed speed, minimal loop)
```

### Which Sketch Should You Use?

- **`esp32_rc_bot/esp32_rc_bot.ino` (Recommended):** Includes selectable speed presets in the web UI, a 150 ms client heartbeat, and automatic motor-stop failsafes if WiFi disconnects or control packets time out (400 ms).
- **`rc_with_peap/rc_with_peap.ino` (Baseline):** Minimal controller running at a fixed PWM speed (`140`) without speed presets or timeout watchdogs.

---

## Hardware & Pinout

Designed for an **ESP32** connected to an **L298N** dual H-bridge motor driver:

| L298N Pin | ESP32 GPIO | Function |
| :--- | :---: | :--- |
| `IN1` (`LEFT_IN1`) | `26` | Left motor direction |
| `IN2` (`LEFT_IN2`) | `27` | Left motor direction |
| `ENA` (`LEFT_ENA`) | `14` | Left motor PWM speed |
| `IN3` (`RIGHT_IN3`) | `25` | Right motor direction |
| `IN4` (`RIGHT_IN4`) | `33` | Right motor direction |
| `ENB` (`RIGHT_ENB`) | `32` | Right motor PWM speed |

- **PWM Configuration:** `1000 Hz`, `8-bit` resolution (`0–255`), configured with `ledcAttach()`.

---

## Setup & Flashing

1. **Open a sketch** in the Arduino IDE (`esp32_rc_bot/esp32_rc_bot.ino` or `rc_with_peap/rc_with_peap.ino`).
2. **Update WiFi credentials** at the top of the `.ino` file:
   ```cpp
   const char* ssid         = "YOUR_WIFI_SSID";
   const char* eap_identity = "YOUR_EAP_IDENTITY";
   const char* eap_username = "YOUR_EAP_USERNAME";
   const char* eap_password = "YOUR_EAP_PASSWORD";
   ```
3. **Select your ESP32 board** (note: uses `ledcAttach(pin, freq, res)` from ESP32 Arduino Core 3.x) and upload the sketch.
4. **Open Serial Monitor** at `115200` baud to view the assigned IP address once connected:
   ```text
   Open this URL on any device: http://<ESP32_IP_ADDRESS>
   ```
5. **Open that URL** in a browser on any device on the same network.

---

## Controls & Web Interface

- **Keyboard:**
  - `W` / `↑` — Forward (`F`)
  - `S` / `↓` — Backward (`B`)
  - `A` / `←` — Left (`L`)
  - `D` / `→` — Right (`R`)
  - `Space` — Stop (`S`)
  - Hold multiple direction keys together for combined commands (`FR`, `FL`, `BR`, `BL`). Releasing keys sends `S` (Stop).
- **Touch / Mouse:** On-screen D-pad and Stop button (`■`).
- **Speed Presets (`esp32_rc_bot.ino` only):**
  - `ECONOMY` (`100`)
  - `STANDARD` (`150`)
  - `SPORT` (`200`, default)
  - `EXTREME` (`250`)

---

## HTTP Endpoints

- `GET /` — Serves the HTML/CSS/JS controller page.
- `GET /cmd?cmd=<DIR>` — Sets motor state (`F`, `B`, `L`, `R`, `FR`, `FL`, `BR`, `BL`, `S`).
- `GET /cmd?spd=<VAL>` (`esp32_rc_bot.ino` only) — Sets PWM speed (`100`, `150`, `200`, or `250`).

---

## Safety Failsafes (`esp32_rc_bot.ino` only)

1. **Client Heartbeat:** While moving, the browser UI resends `/cmd?cmd=<last>` every `150 ms`.
2. **Packet Timeout Watchdog:** If the motors are running and no command is received for `400 ms` (`TIMEOUT_MS`), the ESP32 automatically calls `stopAll()`.
3. **WiFi Disconnect Watchdog:** If `WiFi.status() != WL_CONNECTED` while motors are running, the ESP32 immediately calls `stopAll()`.
