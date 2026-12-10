#include <Arduino.h>
#include <FastLED.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include <math.h>

// Hardware configuration
constexpr uint8_t LED_PIN = 13;
constexpr uint16_t LED_COUNT = 136;
constexpr uint8_t BUTTON_PIN = 14;
constexpr uint8_t SOUND_PIN = 27;
constexpr uint8_t SOUND_ANALOG_PIN = 34;
constexpr uint8_t I2C_SDA_PIN = 21;
constexpr uint8_t I2C_SCL_PIN = 22;
constexpr uint8_t MAX_BRIGHTNESS = 70;
constexpr uint8_t DEFAULT_BRIGHTNESS = 45;
constexpr uint8_t MODE_COUNT = 6;
constexpr uint8_t EYE_SIZE = 8;
constexpr uint8_t LEFT_EYE_START = 0;
constexpr uint8_t RIGHT_EYE_START = 64;
constexpr uint8_t MOUTH_START = 128;

// Change these before sharing the mask. WPA2 passwords must be at least 8 characters.
const char *WIFI_SSID = "LED-Mask-Control";
const char *WIFI_PASSWORD = "change-this-password";

// Many KY-037 boards pull DO low when sound crosses the threshold. Change to HIGH
// if your module's comparator output is active-high.
constexpr uint8_t SOUND_ACTIVE_LEVEL = LOW;
constexpr bool USE_ANALOG_SOUND = true;
constexpr float MIC_NOISE_GATE = 28.0f;
constexpr float MIC_FULL_SCALE = 320.0f;

CRGB leds[LED_COUNT];
WebServer server(80);
Preferences preferences;

uint8_t currentMode = 0;
uint8_t currentBrightness = DEFAULT_BRIGHTNESS;
uint8_t soundLevel = 0;
bool imuReady = false;
bool tiltOverride = false;
bool preferencesReady = false;
bool micBaselineReady = false;
uint8_t imuAddress = 0x68;
float rollDegrees = 0.0f;
float micBaseline = 0.0f;
float micEnvelope = 0.0f;

bool buttonStableState = HIGH;
bool buttonLastReading = HIGH;
uint32_t buttonChangedAt = 0;
uint32_t nextBlinkAt = 0;
uint32_t blinkEndsAt = 0;
uint32_t soundUntil = 0;
uint32_t lastFrameAt = 0;
uint32_t lastImuReadAt = 0;
uint32_t lastMicSampleAt = 0;
bool blinkActive = false;

constexpr uint32_t BUTTON_DEBOUNCE_MS = 35;
constexpr uint32_t FRAME_INTERVAL_MS = 30;
constexpr uint32_t IMU_INTERVAL_MS = 20;
constexpr uint32_t MIC_SAMPLE_INTERVAL_MS = 2;
constexpr uint32_t SOUND_HOLD_MS = 140;
constexpr float TILT_ENTER_DEGREES = 35.0f;
constexpr float TILT_EXIT_DEGREES = 20.0f;

const char CONTROL_PAGE[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#101619">
<title>LED Mask Control</title>
<style>
:root{color-scheme:dark;--bg:#101619;--panel:#1b2528;--ink:#edf5ee;--muted:#a9b9b2;--lime:#c6fa63;--red:#ff5b54}
*{box-sizing:border-box}body{margin:0;background:linear-gradient(145deg,#101619,#17211e 58%,#24251d);color:var(--ink);font:16px system-ui,sans-serif;min-height:100vh;padding:24px}
main{max-width:560px;margin:0 auto}header{display:flex;align-items:center;justify-content:space-between;border-bottom:1px solid #43504b;padding:12px 0 20px}h1{font-size:24px;margin:0;letter-spacing:0}#status{font-size:12px;color:var(--muted)}
section{padding:24px 0;border-bottom:1px solid #43504b}h2{font-size:13px;text-transform:uppercase;letter-spacing:1px;color:var(--muted);margin:0 0 14px}
.modes{display:grid;grid-template-columns:1fr 1fr;gap:10px}.mode{min-height:54px;border:1px solid #43504b;background:var(--panel);color:var(--ink);font:inherit;text-align:left;padding:12px;border-radius:5px}.mode[aria-pressed=true]{border-color:var(--lime);color:var(--lime);box-shadow:inset 3px 0 var(--lime)}
label{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px}input{width:100%;accent-color:var(--lime)}.hint{color:var(--muted);font-size:13px;margin:12px 0 0}#tilt{color:var(--lime)}
@media(max-width:380px){body{padding:16px}.mode{font-size:14px}}
</style>
</head>
<body><main>
<header><h1>Mask controls</h1><span id="status">Connecting…</span></header>
<section><h2>Expression</h2><div class="modes">
<button class="mode" data-mode="0">01 &nbsp; Friendly</button><button class="mode" data-mode="1">02 &nbsp; Angry</button>
<button class="mode" data-mode="2">03 &nbsp; Scanner</button><button class="mode" data-mode="3">04 &nbsp; Neon pulse</button>
<button class="mode" data-mode="4">05 &nbsp; Spooky</button><button class="mode" data-mode="5">06 &nbsp; Spectrum</button>
</div></section>
<section><h2>Brightness</h2><label for="brightness">LED output <span id="brightnessValue">45 / 70</span></label>
<input id="brightness" type="range" min="1" max="70" value="45"></section>
<section><h2>Live state</h2><div>Mode: <span id="modeName">Friendly</span></div><div style="margin-top:10px">Sound level: <span id="soundLevel">0%</span></div><div style="margin-top:10px">Head tilt: <span id="tilt">--</span></div>
<p class="hint">The mask creates its own Wi-Fi network; internet access is not required.</p></section>
</main>
<script>
const names=['Friendly','Angry','Scanner','Neon pulse','Spooky','Spectrum'];
const status=document.querySelector('#status'),modeName=document.querySelector('#modeName'),tilt=document.querySelector('#tilt'),soundLevel=document.querySelector('#soundLevel');
async function send(path){try{const r=await fetch(path);if(!r.ok)throw Error();status.textContent='Connected'}catch(e){status.textContent='Reconnecting…'}}
document.querySelectorAll('.mode').forEach(b=>b.addEventListener('click',()=>send('/mode?value='+b.dataset.mode)));
const slider=document.querySelector('#brightness');slider.addEventListener('input',()=>{document.querySelector('#brightnessValue').textContent=slider.value+' / 70'});slider.addEventListener('change',()=>send('/brightness?value='+slider.value));
async function refresh(){try{const s=await(await fetch('/status')).json();document.querySelectorAll('.mode').forEach(b=>b.setAttribute('aria-pressed',String(Number(b.dataset.mode)===s.mode)));modeName.textContent=names[s.mode]||'Unknown';soundLevel.textContent=Math.round(s.sound*100/255)+'%';tilt.textContent=s.imu?`${s.roll.toFixed(1)}°${s.glitch?' · glitch':''}`:'IMU not detected';if(document.activeElement!==slider){slider.value=s.brightness;document.querySelector('#brightnessValue').textContent=s.brightness+' / 70'}status.textContent='Connected'}catch(e){status.textContent='Reconnecting…'}}
setInterval(refresh,1000);refresh();
</script></body></html>
)HTML";

uint16_t eyeLedIndex(uint16_t eyeStart, uint8_t x, uint8_t y) {
  // Assumes row-major wiring: each row runs left-to-right, top-to-bottom.
  return eyeStart + static_cast<uint16_t>(y) * EYE_SIZE + x;
}

CRGB modeColor() {
  switch (currentMode) {
    case 1: return CRGB(255, 24, 18);
    case 2: return CRGB(35, 230, 190);
    case 3: return CRGB(210, 45, 255);
    case 4: return CRGB(255, 125, 18);
    case 5: return CHSV(static_cast<uint8_t>(millis() / 16), 255, 255);
    default: return CRGB(90, 255, 150);
  }
}

void loadSettings() {
  preferencesReady = preferences.begin("led-mask", false);
  if (!preferencesReady) return;

  currentMode = preferences.getUChar("mode", 0);
  if (currentMode >= MODE_COUNT) currentMode = 0;
  currentBrightness = static_cast<uint8_t>(constrain(
      preferences.getUChar("brightness", DEFAULT_BRIGHTNESS), 1, MAX_BRIGHTNESS));
}

void saveSettings() {
  if (!preferencesReady) return;
  preferences.putUChar("mode", currentMode);
  preferences.putUChar("brightness", currentBrightness);
}

void handleRoot() {
  server.send_P(200, "text/html", CONTROL_PAGE);
}

void handleMode() {
  if (server.hasArg("value")) {
    const int requested = server.arg("value").toInt();
    if (requested >= 0 && requested < MODE_COUNT) {
      const uint8_t newMode = static_cast<uint8_t>(requested);
      if (newMode != currentMode) {
        currentMode = newMode;
        saveSettings();
      }
    }
  }
  server.send(200, "text/plain", "OK");
}

void handleBrightness() {
  if (server.hasArg("value")) {
    const int requested = server.arg("value").toInt();
    const uint8_t newBrightness = static_cast<uint8_t>(constrain(requested, 1, MAX_BRIGHTNESS));
    if (newBrightness != currentBrightness) {
      currentBrightness = newBrightness;
      FastLED.setBrightness(currentBrightness);
      saveSettings();
    }
  }
  server.send(200, "text/plain", "OK");
}

void handleStatus() {
  String json = "{\"mode\":" + String(currentMode) +
                ",\"brightness\":" + String(currentBrightness) +
                ",\"sound\":" + String(soundLevel) +
                ",\"imu\":" + String(imuReady ? "true" : "false") +
                ",\"roll\":" + String(rollDegrees, 1) +
                ",\"glitch\":" + String(tiltOverride ? "true" : "false") + "}";
  server.send(200, "application/json", json);
}

void setupPhoneControl() {
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(WIFI_SSID, WIFI_PASSWORD)) {
    Serial.println("Could not start Wi-Fi access point");
  }
  server.on("/", HTTP_GET, handleRoot);
  server.on("/mode", HTTP_GET, handleMode);
  server.on("/brightness", HTTP_GET, handleBrightness);
  server.on("/status", HTTP_GET, handleStatus);
  server.begin();
  Serial.print("Phone control: connect to ");
  Serial.print(WIFI_SSID);
  Serial.print(" and open http://");
  Serial.println(WiFi.softAPIP());
}

bool writeImuRegister(uint8_t address, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readImuBytes(uint8_t address, uint8_t reg, uint8_t *buffer, uint8_t length) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  const uint8_t received = Wire.requestFrom(address, length, true);
  if (received != length) return false;
  for (uint8_t i = 0; i < length; ++i) buffer[i] = Wire.read();
  return true;
}

bool beginImu() {
  constexpr uint8_t candidates[] = {0x68, 0x69};
  for (uint8_t address : candidates) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() != 0) continue;
    if (writeImuRegister(address, 0x6B, 0x00) &&  // Exit sleep
        writeImuRegister(address, 0x1C, 0x00)) {  // Accelerometer +/-2 g
      imuAddress = address;
      return true;
    }
  }
  return false;
}

void readButton(uint32_t now) {
  const bool reading = digitalRead(BUTTON_PIN);
  if (reading != buttonLastReading) {
    buttonLastReading = reading;
    buttonChangedAt = now;
  }
  if (now - buttonChangedAt >= BUTTON_DEBOUNCE_MS && reading != buttonStableState) {
    buttonStableState = reading;
    if (buttonStableState == LOW) {
      currentMode = (currentMode + 1) % MODE_COUNT;
      saveSettings();
    }
  }
}

void readSensors(uint32_t now) {
  const bool digitalSoundDetected = !USE_ANALOG_SOUND &&
                                    digitalRead(SOUND_PIN) == SOUND_ACTIVE_LEVEL;
  if (digitalSoundDetected) {
    soundUntil = now + SOUND_HOLD_MS;
  }

  if (USE_ANALOG_SOUND && now - lastMicSampleAt >= MIC_SAMPLE_INTERVAL_MS) {
    lastMicSampleAt = now;
    const float sample = static_cast<float>(analogRead(SOUND_ANALOG_PIN));
    if (!micBaselineReady) {
      micBaseline = sample;
      micBaselineReady = true;
    } else {
      const float deviation = fabsf(sample - micBaseline);
      const float smoothing = deviation > micEnvelope ? 0.35f : 0.08f;
      micEnvelope += (deviation - micEnvelope) * smoothing;
      micBaseline += (sample - micBaseline) * 0.002f;
    }

    const float scaledLevel = (micEnvelope - MIC_NOISE_GATE) *
                              (255.0f / (MIC_FULL_SCALE - MIC_NOISE_GATE));
    soundLevel = scaledLevel <= 0.0f ? 0 :
                 scaledLevel >= 255.0f ? 255 : static_cast<uint8_t>(scaledLevel);
    if (digitalSoundDetected && soundLevel < 70) soundLevel = 70;
  } else if (digitalSoundDetected) {
    soundLevel = 180;
  } else if (now >= soundUntil && !USE_ANALOG_SOUND) {
    soundLevel = 0;
  }

  if (!imuReady || now - lastImuReadAt < IMU_INTERVAL_MS) return;
  lastImuReadAt = now;

  uint8_t raw[6];
  if (!readImuBytes(imuAddress, 0x3B, raw, sizeof(raw))) {
    imuReady = false;
    Serial.println("MPU-6500 read failed; tilt override disabled");
    return;
  }

  const int16_t accelY = static_cast<int16_t>((raw[2] << 8) | raw[3]);
  const int16_t accelZ = static_cast<int16_t>((raw[4] << 8) | raw[5]);
  rollDegrees = atan2f(static_cast<float>(accelY), static_cast<float>(accelZ)) * 180.0f / PI;
  const float sidewaysTilt = fabsf(rollDegrees);
  if (!tiltOverride && sidewaysTilt >= TILT_ENTER_DEGREES) tiltOverride = true;
  if (tiltOverride && sidewaysTilt <= TILT_EXIT_DEGREES) tiltOverride = false;
}

void scheduleNextBlink(uint32_t now) {
  nextBlinkAt = now + 2800 + random(0, 1800);
}

void updateEyes(uint32_t now) {
  const CRGB color = modeColor();
  if (currentMode == 0 && !blinkActive && now >= nextBlinkAt) {
    blinkActive = true;
    blinkEndsAt = now + 150;
  }
  if (blinkActive && now >= blinkEndsAt) {
    blinkActive = false;
    scheduleNextBlink(now);
  }

  for (uint8_t eyeNumber = 0; eyeNumber < 2; ++eyeNumber) {
    const uint16_t eyeStart = eyeNumber == 0 ? LEFT_EYE_START : RIGHT_EYE_START;
    for (uint8_t y = 0; y < EYE_SIZE; ++y) {
      for (uint8_t x = 0; x < EYE_SIZE; ++x) {
        CRGB pixel = CRGB::Black;
        const int centerDistance = abs(static_cast<int>(x) - 3) + abs(static_cast<int>(y) - 3);

        if (currentMode == 0) {
          const bool eyeShape = y >= 1 && y <= 6 && x >= 1 && x <= 6 &&
                                (y != 1 || (x >= 2 && x <= 5)) &&
                                (y != 6 || (x >= 2 && x <= 5));
          if (blinkActive && eyeShape) {
            if (y == 3) pixel = CRGB(100, 45, 12);
          } else if (eyeShape) {
            pixel = color;
            pixel.nscale8(static_cast<uint8_t>(210 - abs(3 - static_cast<int>(y)) * 25));
          }
        } else if (currentMode == 1) {
          const bool angryShape = y >= 1 && y <= 6 && x >= (y <= 2 ? 1 : 2) &&
                                  x <= 6 && !(y == 6 && (x == 1 || x == 6));
          if (angryShape) pixel = color;
          if ((y == 1 && x >= 1 && x <= 4) || (y == 2 && x == 1)) pixel = CRGB(60, 0, 0);
        } else if (currentMode == 2) {
          const uint8_t sweep = static_cast<uint8_t>((now / 120) % 8);
          const uint8_t distance = static_cast<uint8_t>(abs(static_cast<int>(x) - sweep));
          const bool outline = (y == 1 || y == 6) && x >= 1 && x <= 6;
          const bool scanner = distance == 0 && y >= 2 && y <= 5;
          if (outline) pixel = CRGB(8, 45, 38);
          if (scanner) {
            pixel = color;
            pixel.nscale8(255 - distance * 45);
          }
        } else if (currentMode == 3) {
          const uint8_t pulse = static_cast<uint8_t>(130 + 100 * sinf(now / 420.0f));
          const bool neonRing = centerDistance >= 2 && centerDistance <= 5;
          if (neonRing) {
            pixel = color;
            pixel.nscale8(pulse);
          }
          if (centerDistance == 0) pixel = CRGB(80, 255, 220);
        } else if (currentMode == 4) {
          const bool spookyEye = y >= 1 && y <= 6 && x >= 1 && x <= 6;
          if (spookyEye) pixel = centerDistance <= 1 ? CRGB(18, 5, 0) : color;
        } else {
          const bool rainbowEye = y >= 1 && y <= 6 && x >= 1 && x <= 6;
          if (rainbowEye) {
            const uint8_t hue = static_cast<uint8_t>(now / 10 + x * 15 + y * 18);
            pixel = CHSV(hue, 240, 255);
          }
        }
        leds[eyeLedIndex(eyeStart, x, y)] = pixel;
      }
    }
  }
}

void updateMouth(uint32_t now) {
  uint8_t level = soundLevel;
  if (level == 0 && static_cast<int32_t>(soundUntil - now) > 0) level = 70;
  const CRGB color = modeColor();
  if (level == 0) {
    leds[MOUTH_START + 3] = color;
    leds[MOUTH_START + 3].nscale8(18);
    leds[MOUTH_START + 4] = color;
    leds[MOUTH_START + 4].nscale8(18);
    return;
  }

  const uint8_t bars = static_cast<uint8_t>((level * 4 + 254) / 255);
  const uint8_t intensity = static_cast<uint8_t>(55 + level * 200 / 255);
  for (uint8_t x = 0; x < 8; ++x) {
    const uint8_t distance = static_cast<uint8_t>(min(abs(static_cast<int>(x) - 3),
                                                       abs(static_cast<int>(x) - 4)));
    if (distance < bars) {
      leds[MOUTH_START + x] = color;
      leds[MOUTH_START + x].nscale8(intensity);
    }
  }
}

void updateGlitch(uint32_t now) {
  for (uint16_t i = 0; i < LED_COUNT; ++i) {
    const bool lit = ((i * 13 + now / 35) % 11) < 4;
    leds[i] = lit ? (((i + now / 90) % 3 == 0) ? CRGB::White : CRGB::Red) : CRGB::Black;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  if (!USE_ANALOG_SOUND) pinMode(SOUND_PIN, INPUT);
  analogReadResolution(12);

  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, LED_COUNT);
  loadSettings();
  FastLED.setBrightness(currentBrightness);
  FastLED.clear(true);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  imuReady = beginImu();
  Serial.println(imuReady ? "MPU-6500 ready" : "MPU-6500 not found; continuing without tilt override");

  randomSeed(esp_random());
  scheduleNextBlink(millis());
  setupPhoneControl();
}

void loop() {
  const uint32_t now = millis();
  server.handleClient();
  readButton(now);
  readSensors(now);

  if (now - lastFrameAt >= FRAME_INTERVAL_MS) {
    lastFrameAt = now;
    FastLED.clear();
    if (tiltOverride) {
      updateGlitch(now);
    } else {
      updateEyes(now);
      updateMouth(now);
    }
    FastLED.show();
  }
}
