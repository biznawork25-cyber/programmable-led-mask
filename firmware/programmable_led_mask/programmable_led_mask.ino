#include <Arduino.h>
#include <ArduinoOTA.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>
#include <FastLED.h>
#include <ESPmDNS.h>
#include <IRremote.hpp>
#include <Preferences.h>
#include <PubSubClient.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <WebSocketsServer.h>
#include <Wire.h>
#include <esp_sleep.h>
#include <esp_task_wdt.h>
#include <math.h>

#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef MASK_AP_SSID
#define MASK_AP_SSID "HalloweenMask"
#endif
#ifndef MASK_AP_PASSWORD
#define MASK_AP_PASSWORD "change-this-password"
#endif
#ifndef MASK_OTA_PASSWORD
#define MASK_OTA_PASSWORD "change-this-ota-password"
#endif
#ifndef WIFI_STA_SSID_1
#define WIFI_STA_SSID_1 ""
#define WIFI_STA_PASSWORD_1 ""
#endif
#ifndef WIFI_STA_SSID_2
#define WIFI_STA_SSID_2 ""
#define WIFI_STA_PASSWORD_2 ""
#endif
#ifndef WIFI_STA_SSID_3
#define WIFI_STA_SSID_3 ""
#define WIFI_STA_PASSWORD_3 ""
#endif
#ifndef MQTT_HOST
#define MQTT_HOST ""
#define MQTT_PORT 1883
#define MQTT_USER ""
#define MQTT_PASSWORD ""
#endif

// Hardware configuration
constexpr uint8_t LED_PIN = 13;
constexpr uint16_t LED_COUNT = 136;
constexpr uint8_t BUTTON_PIN = 14;
constexpr uint8_t SOUND_PIN = 27;
constexpr uint8_t SOUND_ANALOG_PIN = 34;
constexpr uint8_t BATTERY_SENSE_PIN = 35;
constexpr uint8_t STATUS_LED_PIN = 2;
constexpr uint8_t IR_RECEIVE_PIN = 26;
constexpr uint8_t I2C_SDA_PIN = 21;
constexpr uint8_t I2C_SCL_PIN = 22;
constexpr uint8_t HARD_BRIGHTNESS_LIMIT = 70;
constexpr uint8_t DEFAULT_BRIGHTNESS = 45;
constexpr uint8_t MODE_COUNT = 14;
constexpr uint8_t EYE_SIZE = 8;
constexpr uint8_t LEFT_EYE_START = 0;
constexpr uint8_t RIGHT_EYE_START = 64;
constexpr uint8_t MOUTH_START = 128;

// New mode indices (v1.5.0+)
constexpr uint8_t MODE_MATRIX = 9;
constexpr uint8_t MODE_HEARTBEAT = 10;
constexpr uint8_t MODE_SKELETON = 11;
constexpr uint8_t MODE_HOLIDAY = 12;
constexpr uint8_t MODE_PARTY = 13;

// Many KY-037 boards pull DO low when sound crosses the threshold. Change to HIGH
// if your module's comparator output is active-high.
constexpr uint8_t SOUND_ACTIVE_LEVEL = LOW;
constexpr bool USE_ANALOG_SOUND = true;
constexpr float DEFAULT_MIC_NOISE_GATE = 28.0f;
constexpr float DEFAULT_MIC_FULL_SCALE = 320.0f;
constexpr float BATTERY_DIVIDER_RATIO = 2.0f;
constexpr float BATTERY_LOW_WARNING_V = 4.6f;
constexpr float BATTERY_CRITICAL_V = 4.4f;
constexpr char FIRMWARE_VERSION_TEXT[] = "1.5.1";

CRGB leds[LED_COUNT];
AsyncWebServer server(80);
WebSocketsServer webSocket(81);
DNSServer dnsServer;
WiFiMulti wifiMulti;
WiFiClient mqttTransport;
PubSubClient mqttClient(mqttTransport);
Preferences preferences;

uint8_t currentMode = 0;
uint8_t currentBrightness = DEFAULT_BRIGHTNESS;
uint8_t brightnessCap = HARD_BRIGHTNESS_LIMIT;
uint8_t soundLevel = 0;
bool displayEnabled = true;
bool imuReady = false;
bool tiltOverride = false;
bool preferencesReady = false;
bool micBaselineReady = false;
bool micFault = false;
bool batteryReady = false;
uint8_t imuAddress = 0x68;
float rollDegrees = 0.0f;
float rawRollDegrees = 0.0f;
float rollZero = 0.0f;
float tiltEnterDegrees = 35.0f;
float tiltExitDegrees = 20.0f;
float micNoiseGate = DEFAULT_MIC_NOISE_GATE;
float micFullScale = DEFAULT_MIC_FULL_SCALE;
float batteryVoltage = 0.0f;
float batteryPercent = 0.0f;
float batteryScale = 1.0f;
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
uint32_t micRailSince = 0;
uint32_t lastBatteryReadAt = 0;
uint32_t buttonDownAt = 0;
uint32_t lastStatusBroadcastAt = 0;
uint32_t lastMqttAttemptAt = 0;
uint32_t lastMqttPublishAt = 0;
uint32_t lastWifiCheckAt = 0;
uint32_t lastStatusLedAt = 0;
uint32_t lastFrameCountAt = 0;
uint32_t frameCount = 0;
uint32_t framesPerSecond = 0;
uint32_t bootAt = 0;
uint32_t blinkIntervalMs = 3600;
bool otaReady = false;
bool updateAuthorized = false;
uint32_t restartAt = 0;
uint32_t sleepAt = 0;
uint8_t statusLedState = LOW;
bool blinkActive = false;
bool factoryResetHandled = false;
uint32_t savedModeColors[MODE_COUNT] = {0x5AFF96, 0xFF1812, 0x23E6BE, 0xD22DFF, 0xFF7D12, 0xD22DFF, 0x00C864, 0x2878FF, 0x808080};
bool savedModeColorEnabled[MODE_COUNT] = {};
uint32_t customEyePixels[128] = {};
uint32_t faceUploadPixels[128] = {};
bool customEyePixelsEnabled = false;
char faceUploadBuffer[1024];
size_t faceUploadLength = 0;
bool faceUploadValid = true;
bool faceUploadComplete = false;
volatile int pendingMqttMode = -1;
volatile int pendingMqttBrightness = -1;
volatile int pendingMqttDisplay = -1;

// Added in v1.4.0: automatic expression rotation and device diagnostics.
bool autoCycleEnabled = false;
uint32_t autoCycleIntervalMs = 15000;
uint32_t lastAutoCycleAt = 0;
uint32_t bootCount = 0;
bool nightModeEnabled = false;
uint8_t nightBrightnessCap = 12;

// Added in v1.5.0: text scrolling and gesture control.
char scrollText[128] = "";
uint8_t scrollTextLength = 0;
bool scrollTextEnabled = false;
uint32_t scrollTextColor = 0x00FF46;
uint32_t lastScrollStepAt = 0;
int8_t scrollPosition = 0;
constexpr uint32_t SCROLL_STEP_MS = 120;

bool gestureEnabled = false;
uint32_t lastGestureAt = 0;
float lastRollForGesture = 0.0f;

constexpr uint32_t MIN_AUTO_CYCLE_MS = 5000;
constexpr uint32_t MAX_AUTO_CYCLE_MS = 120000;

constexpr uint32_t BUTTON_DEBOUNCE_MS = 35;
constexpr uint32_t FRAME_INTERVAL_MS = 30;
constexpr uint32_t IMU_INTERVAL_MS = 20;
constexpr uint32_t MIC_SAMPLE_INTERVAL_MS = 2;
constexpr uint32_t BATTERY_SAMPLE_INTERVAL_MS = 500;
constexpr uint32_t FACTORY_RESET_HOLD_MS = 8000;
constexpr uint32_t SOUND_HOLD_MS = 140;
constexpr float BATTERY_EMPTY_V = 4.4f;
constexpr float BATTERY_FULL_V = 5.6f;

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
label{display:flex;justify-content:space-between;align-items:center;margin:14px 0 8px}input[type=range]{width:100%;accent-color:var(--lime)}input[type=file]{width:100%;margin:12px 0}.hint{color:var(--muted);font-size:13px;margin:12px 0 0}#tilt{color:var(--lime)}
.action{min-height:42px;border:1px solid #65746d;background:#24302c;color:var(--ink);padding:8px 12px;border-radius:4px;font:inherit;margin:6px 6px 0 0}.action.primary{border-color:var(--lime);color:var(--lime)}.readings{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:12px}.reading{background:var(--panel);padding:10px;border-left:2px solid #718477}.small{color:var(--muted);font-size:12px}
.eye-grids{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}.eye-grid{display:grid;grid-template-columns:repeat(8,1fr);aspect-ratio:1;margin-top:8px}.pixel{aspect-ratio:1;min-width:0;padding:0;border:1px solid #53615b;background:#000}.eye-title{font-size:12px;color:var(--muted)}
@media(max-width:380px){body{padding:16px}.mode{font-size:14px}}
</style>
</head>
<body><main>
<header><h1>Mask controls</h1><span id="status">Connecting…</span></header>
<section><h2>Expression</h2><div class="modes">
<button class="mode" data-mode="0">01 &nbsp; Friendly</button><button class="mode" data-mode="1">02 &nbsp; Angry</button>
<button class="mode" data-mode="2">03 &nbsp; Scanner</button><button class="mode" data-mode="3">04 &nbsp; Neon pulse</button>
<button class="mode" data-mode="4">05 &nbsp; Spooky</button><button class="mode" data-mode="5">06 &nbsp; Spectrum</button>
<button class="mode" data-mode="6">07 &nbsp; Happy</button><button class="mode" data-mode="7">08 &nbsp; Sad</button>
<button class="mode" data-mode="8">09 &nbsp; Dead</button>
<button class="mode" data-mode="9">10 &nbsp; Matrix rain</button><button class="mode" data-mode="10">11 &nbsp; Heartbeat</button>
<button class="mode" data-mode="11">12 &nbsp; Skeleton</button><button class="mode" data-mode="12">13 &nbsp; Holiday</button>
<button class="mode" data-mode="13">14 &nbsp; Party</button>
</div></section>
<section><h2>Pixel face</h2><label for="faceColor">Brush color <input id="faceColor" type="color" value="#ffffff"></label><div class="eye-grids"><div><div class="eye-title">Left eye</div><div class="eye-grid" id="leftEyeGrid"></div></div><div><div class="eye-title">Right eye</div><div class="eye-grid" id="rightEyeGrid"></div></div></div><button class="action primary" id="saveFace">Save face</button><button class="action" id="clearFace">Clear face</button><button class="action" id="animatedEyes">Use animated eyes</button><form action="/facefile" method="post" enctype="multipart/form-data"><input type="file" name="face" accept=".txt,.hex,text/plain" required><button class="action" type="submit">Upload RGB text</button></form><p class="hint">Upload exactly 128 six-digit RGB colors (768 hex digits); commas and whitespace are allowed. Pixel art replaces eye animation; sound-reactive mouth remains active.</p></section>
<section><h2>Scrolling text</h2><label for="scrollText">Message <input id="scrollText" type="text" maxlength="120" placeholder="Type text + emoji..."></label><label for="scrollColor">Color <input id="scrollColor" type="color" value="#00ff46"></label><label for="scrollSpeed">Speed <span id="scrollSpeedValue">120 ms</span></label><input id="scrollSpeed" type="range" min="40" max="500" value="120"><button class="action primary" id="sendScrollText">Send text</button><button class="action" id="clearScrollText">Stop scrolling</button><button class="action" id="toggleGesture">Enable gesture</button><p class="hint">Text scrolls across both eyes. Emoji are rendered as 8×8 patterns. Gesture control: tilt head left/right to cycle modes.</p></section>
<section><h2>Brightness</h2><label for="brightness">LED output <span id="brightnessValue">45 / 70</span></label>
<input id="brightness" type="range" min="1" max="70" value="45"></section>
<section><h2>Tuning</h2>
<label for="cap">Brightness ceiling <span id="capValue">70</span></label><input id="cap" type="range" min="1" max="70" value="70">
<label for="tiltThreshold">Tilt trigger <span id="tiltValue">35°</span></label><input id="tiltThreshold" type="range" min="10" max="80" value="35">
<label for="hysteresis">Tilt hysteresis <span id="hysteresisValue">15°</span></label><input id="hysteresis" type="range" min="5" max="40" value="15">
<label for="micGate">Mic noise gate <span id="micGateValue">28</span></label><input id="micGate" type="range" min="0" max="1500" value="28">
<label for="micScale">Mic full scale <span id="micScaleValue">320</span></label><input id="micScale" type="range" min="50" max="4095" value="320">
<label for="blink">Friendly blink interval <span id="blinkValue">3.6 s</span></label><input id="blink" type="range" min="1000" max="15000" step="500" value="3600">
<label for="color">Current mode color</label><input id="color" type="color" value="#5aff96">
<button class="action" id="calibrate">Calibrate upright</button></section>
<section><h2>Presets</h2><div class="readings" id="presets"></div></section>
<section><h2>Live state</h2><div class="readings"><div class="reading">Battery <strong id="battery">--</strong></div><div class="reading">Audio <strong id="soundLevel">0%</strong></div><div class="reading">Tilt <strong id="tilt">--</strong></div><div class="reading">FPS <strong id="fps">--</strong></div></div>
<p class="hint">Mode <span id="modeName">Friendly</span> · <span id="connection">AP fallback</span> · <span id="version">v--</span> · uptime <span id="uptime">--</span></p>
<button class="action" id="displayPower">Turn LEDs off</button><button class="action" id="reboot">Reboot</button><button class="action" id="sleep">Deep sleep</button></section>
<section><h2>Firmware update</h2><form action="/update" method="post" enctype="multipart/form-data"><input type="file" name="firmware" accept=".bin" required><button class="action primary" type="submit">Upload firmware</button></form><p class="hint">Requires admin authentication. PlatformIO OTA is also available on the configured Wi-Fi network.</p></section>
<section><h2>Sensor details</h2><div>Head roll: <span id="rawTilt">--</span></div><div style="margin-top:10px">Battery state: <span id="batteryState">--</span></div><label for="batteryReference">Pack voltage from multimeter</label><input id="batteryReference" type="number" min="3.8" max="6.2" step="0.01" placeholder="e.g. 4.92"><button class="action" id="calibrateBattery">Calibrate divider</button><p class="hint">Measure the connected pack with a multimeter, then enter that reading. Percentage remains an approximate NiMH estimate.</p>
<p class="hint">The mask creates its own Wi-Fi network; internet access is not required.</p></section>
</main>
<script>
const names=['Friendly','Angry','Scanner','Neon pulse','Spooky','Spectrum','Happy','Sad','Dead','Matrix rain','Heartbeat','Skeleton','Holiday','Party'];
const status=document.querySelector('#status'),modeName=document.querySelector('#modeName'),tilt=document.querySelector('#tilt'),soundLevel=document.querySelector('#soundLevel');
async function send(path){try{const r=await fetch(path);if(!r.ok)throw Error();status.textContent='Connected'}catch(e){status.textContent='Reconnecting…'}}
document.querySelectorAll('.mode').forEach(b=>b.addEventListener('click',()=>send('/mode?value='+b.dataset.mode)));
const facePixels=Array(128).fill('000000');for(let pixelIndex=0;pixelIndex<128;pixelIndex++){const eyeGrid=pixelIndex<64?'leftEyeGrid':'rightEyeGrid',eyePixel=pixelIndex%64,pixelButton=document.createElement('button');pixelButton.type='button';pixelButton.className='pixel';pixelButton.setAttribute('aria-label',`${eyeGrid==='leftEyeGrid'?'Left':'Right'} pixel ${eyePixel+1}`);pixelButton.addEventListener('click',()=>{facePixels[pixelIndex]=document.querySelector('#faceColor').value.slice(1);pixelButton.style.background='#'+facePixels[pixelIndex]});document.querySelector('#'+eyeGrid).append(pixelButton)}
fetch('/face').then(async response=>{const face=await response.json();if(face.enabled){for(let pixelIndex=0;pixelIndex<128;pixelIndex++){facePixels[pixelIndex]=face.pixels.slice(pixelIndex*6,pixelIndex*6+6);document.querySelectorAll('.pixel')[pixelIndex].style.background='#'+facePixels[pixelIndex]}}}).catch(()=>{});
document.querySelector('#saveFace').addEventListener('click',()=>fetch('/face',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({pixels:facePixels.join('')})}));document.querySelector('#clearFace').addEventListener('click',()=>{facePixels.fill('000000');document.querySelectorAll('.pixel').forEach(p=>p.style.background='#000');document.querySelector('#saveFace').click()});document.querySelector('#animatedEyes').addEventListener('click',()=>fetch('/face?reset=1',{method:'POST'}));
const slider=document.querySelector('#brightness');slider.addEventListener('input',()=>{document.querySelector('#brightnessValue').textContent=slider.value+' / 70'});slider.addEventListener('change',()=>send('/brightness?value='+slider.value));
const controls=['cap','tiltThreshold','hysteresis','micGate','micScale','blink'];
function showValue(id,value){document.querySelector('#'+id+'Value').textContent=value}
function setControl(id,value,label){const el=document.querySelector('#'+id);if(document.activeElement!==el)el.value=value;showValue(id,label)}
async function saveTuning(){const q=new URLSearchParams({cap:document.querySelector('#cap').value,tilt:document.querySelector('#tiltThreshold').value,hysteresis:document.querySelector('#hysteresis').value,micGate:document.querySelector('#micGate').value,micScale:document.querySelector('#micScale').value,blink:document.querySelector('#blink').value});await fetch('/settings',{method:'POST',body:q})}
controls.forEach(id=>{const el=document.querySelector('#'+id);el.addEventListener('input',()=>{const v=el.value;showValue(id,id==='blink'?(Number(v)/1000).toFixed(1)+' s':id==='tiltThreshold'||id==='hysteresis'?v+'°':v)});el.addEventListener('change',saveTuning)});
document.querySelector('#color').addEventListener('change',()=>fetch('/settings',{method:'POST',body:new URLSearchParams({color:document.querySelector('#color').value.slice(1)})}));document.querySelector('#calibrate').addEventListener('click',()=>fetch('/calibrate',{method:'POST'}));document.querySelector('#calibrateBattery').addEventListener('click',async()=>{const r=await fetch('/settings',{method:'POST',body:new URLSearchParams({batteryReference:document.querySelector('#batteryReference').value})});status.textContent=await r.text()});document.querySelector('#displayPower').addEventListener('click',()=>fetch('/display',{method:'POST'}));document.querySelector('#reboot').addEventListener('click',()=>fetch('/reboot',{method:'POST'}));document.querySelector('#sleep').addEventListener('click',()=>fetch('/sleep',{method:'POST'}));
document.querySelector('#presets').innerHTML=Array.from({length:5},(_,i)=>`<div class="reading">Preset ${i+1}<br><button class="action" data-slot="${i+1}" data-preset="save">Save</button><button class="action" data-slot="${i+1}" data-preset="load">Load</button></div>`).join('');document.querySelectorAll('[data-preset]').forEach(b=>b.addEventListener('click',()=>fetch(`/preset?slot=${b.dataset.slot}&action=${b.dataset.preset}`)));

// Scrolling text controls
document.querySelector('#scrollSpeed').addEventListener('input',()=>showValue('scrollSpeed',document.querySelector('#scrollSpeed').value+' ms'));
document.querySelector('#sendScrollText').addEventListener('click',()=>{const text=document.querySelector('#scrollText').value;const color=document.querySelector('#scrollColor').value.slice(1);const speed=document.querySelector('#scrollSpeed').value;fetch('/scroll',{method:'POST',body:new URLSearchParams({text:text,color:color,speed:speed})})});
document.querySelector('#clearScrollText').addEventListener('click',()=>fetch('/scroll',{method:'POST',body:new URLSearchParams({clear:'1'})}));
document.querySelector('#toggleGesture').addEventListener('click',()=>fetch('/gesture',{method:'POST'}));

function update(s){document.querySelectorAll('.mode').forEach(b=>b.setAttribute('aria-pressed',String(Number(b.dataset.mode)===s.mode)));modeName.textContent=names[s.mode]||'Unknown';document.querySelector('#displayPower').textContent=s.display?'Turn LEDs off':'Turn LEDs on';soundLevel.textContent=Math.round(s.sound*100/255)+'%'+(s.soundFault?' · mic fault':'');tilt.textContent=s.imu?(s.glitch?'GLITCH':'upright'):'IMU unavailable';document.querySelector('#rawTilt').textContent=s.imu?s.roll.toFixed(1)+'°':'--';document.querySelector('#battery').textContent=s.batteryReady?s.battery.toFixed(2)+' V':'not detected';document.querySelector('#batteryState').textContent=s.batteryReady?Math.round(s.batteryPercent)+'%'+(s.battery<4.6?' · low':''):'check divider';document.querySelector('#fps').textContent=s.fps;document.querySelector('#version').textContent='v'+s.version;document.querySelector('#uptime').textContent=Math.floor(s.uptime/3600)+'h '+Math.floor(s.uptime%3600/60)+'m';document.querySelector('#connection').textContent=s.sta?'Wi-Fi + AP':'AP fallback';slider.max=s.cap;if(document.activeElement!==slider){slider.value=s.brightness;document.querySelector('#brightnessValue').textContent=s.brightness+' / '+s.cap}setControl('cap',s.cap,s.cap);setControl('tiltThreshold',s.tiltEnter,s.tiltEnter+'°');setControl('hysteresis',s.tiltEnter-s.tiltExit,(s.tiltEnter-s.tiltExit)+'°');setControl('micGate',s.micGate,s.micGate);setControl('micScale',s.micScale,s.micScale);setControl('blink',s.blink,(s.blink/1000).toFixed(1)+' s');if(document.activeElement!==document.querySelector('#color'))document.querySelector('#color').value=s.color;document.querySelector('#toggleGesture').textContent=s.gesture?'Disable gesture':'Enable gesture';document.querySelector('#toggleGesture').className=s.gesture?'action':'action primary'}
let socket;function connectSocket(){socket=new WebSocket('ws://'+location.hostname+':81/');socket.onopen=()=>status.textContent='Live';socket.onmessage=event=>{try{update(JSON.parse(event.data))}catch(error){status.textContent='Invalid status'}};socket.onclose=()=>{status.textContent='Polling';setTimeout(connectSocket,2500)}}
connectSocket();setInterval(async()=>{if(!socket||socket.readyState!==WebSocket.OPEN){try{update(await(await fetch('/status')).json())}catch(e){status.textContent='Reconnecting…'}}},2000);
</script></body></html>
)HTML";

uint16_t eyeLedIndex(uint16_t eyeStart, uint8_t x, uint8_t y) {
  // Assumes row-major wiring: each row runs left-to-right, top-to-bottom.
  return eyeStart + static_cast<uint16_t>(y) * EYE_SIZE + x;
}

CRGB modeColor() {
  if (savedModeColorEnabled[currentMode]) {
    const uint32_t rgb = savedModeColors[currentMode];
    return CRGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
  }
  switch (currentMode) {
    case 1: return CRGB(255, 24, 18);
    case 2: return CRGB(35, 230, 190);
    case 3: return CRGB(210, 45, 255);
    case 4: return CRGB(255, 125, 18);
    case 5: return CHSV(static_cast<uint8_t>(millis() / 16 + soundLevel), 255, 255);
    case 6: return CRGB(0, 200, 100);
    case 7: return CRGB(40, 120, 255);
    case 8: return CRGB(96, 96, 96);
    case 9: return CRGB(0, 255, 70);   // Matrix green
    case 10: return CRGB(255, 50, 80); // Heartbeat red
    case 11: return CRGB(200, 200, 200); // Skeleton white/gray
    case 12: return CRGB(255, 100, 0); // Holiday orange/red
    case 13: return CHSV(static_cast<uint8_t>(millis() / 8), 255, 255); // Party rainbow
    default: return CRGB(90, 255, 150);
  }
}

void loadSettings() {
  preferencesReady = preferences.begin("led-mask", false);
  if (!preferencesReady) return;

  currentMode = preferences.getUChar("mode", 0);
  if (currentMode >= MODE_COUNT) currentMode = 0;
  displayEnabled = preferences.getBool("displayOn", true);
    brightnessCap = static_cast<uint8_t>(constrain(
      preferences.getUChar("cap", HARD_BRIGHTNESS_LIMIT), 1, HARD_BRIGHTNESS_LIMIT));
  currentBrightness = static_cast<uint8_t>(constrain(
      preferences.getUChar("brightness", DEFAULT_BRIGHTNESS), 1, brightnessCap));
    tiltEnterDegrees = constrain(preferences.getFloat("tiltEnter", 35.0f), 10.0f, 80.0f);
    tiltExitDegrees = constrain(preferences.getFloat("tiltExit", 20.0f), 5.0f, tiltEnterDegrees - 1.0f);
    micNoiseGate = constrain(preferences.getFloat("micGate", DEFAULT_MIC_NOISE_GATE), 0.0f, 1500.0f);
    micFullScale = constrain(preferences.getFloat("micScale", DEFAULT_MIC_FULL_SCALE), micNoiseGate + 1.0f, 4095.0f);
    rollZero = preferences.getFloat("rollZero", 0.0f);
    blinkIntervalMs = constrain(preferences.getUInt("blink", 3600), 1000UL, 15000UL);
    preferences.getBytes("colors", savedModeColors, sizeof(savedModeColors));
    preferences.getBytes("colorOn", savedModeColorEnabled, sizeof(savedModeColorEnabled));
    preferences.getBytes("facePx", customEyePixels, sizeof(customEyePixels));
    customEyePixelsEnabled = preferences.getBool("faceOn", false);
    batteryScale = constrain(preferences.getFloat("batteryScale", 1.0f), 0.5f, 1.5f);
    autoCycleEnabled = preferences.getBool("autoCycle", false);
    autoCycleIntervalMs = constrain(preferences.getUInt("cycleMs", 15000), MIN_AUTO_CYCLE_MS, MAX_AUTO_CYCLE_MS);
    nightModeEnabled = preferences.getBool("night", false);
    nightBrightnessCap = static_cast<uint8_t>(constrain(
      preferences.getUChar("nightCap", 12), 1, HARD_BRIGHTNESS_LIMIT));
    bootCount = preferences.getUInt("boots", 0) + 1;
    preferences.putUInt("boots", bootCount);
}

void saveSettings() {
  if (!preferencesReady) return;
  preferences.putUChar("mode", currentMode);
  preferences.putUChar("brightness", currentBrightness);
  preferences.putUChar("cap", brightnessCap);
  preferences.putFloat("tiltEnter", tiltEnterDegrees);
  preferences.putFloat("tiltExit", tiltExitDegrees);
  preferences.putFloat("micGate", micNoiseGate);
  preferences.putFloat("micScale", micFullScale);
  preferences.putFloat("rollZero", rollZero);
  preferences.putUInt("blink", blinkIntervalMs);
  preferences.putBytes("colors", savedModeColors, sizeof(savedModeColors));
  preferences.putBytes("colorOn", savedModeColorEnabled, sizeof(savedModeColorEnabled));
  preferences.putBytes("facePx", customEyePixels, sizeof(customEyePixels));
  preferences.putBool("faceOn", customEyePixelsEnabled);
  preferences.putFloat("batteryScale", batteryScale);
  preferences.putBool("displayOn", displayEnabled);
}

bool requestHasArg(AsyncWebServerRequest *request, const char *name) {
  return request->hasParam(name) || request->hasParam(name, true);
}

String requestArg(AsyncWebServerRequest *request, const char *name) {
  const AsyncWebParameter *parameter = request->hasParam(name, true) ?
                                       request->getParam(name, true) : request->getParam(name);
  return parameter ? parameter->value() : String();
}

void handleRoot(AsyncWebServerRequest *request) {
  request->send(200, "text/html", CONTROL_PAGE);
}

void handleMode(AsyncWebServerRequest *request) {
  if (requestHasArg(request, "value")) {
    const int requested = requestArg(request, "value").toInt();
    if (requested >= 0 && requested < MODE_COUNT) {
      const uint8_t newMode = static_cast<uint8_t>(requested);
      if (newMode != currentMode) {
        currentMode = newMode;
      }
      displayEnabled = true;
      saveSettings();
    }
  }
  request->send(200, "text/plain", "OK");
}

void handleBrightness(AsyncWebServerRequest *request) {
  if (requestHasArg(request, "value")) {
    const int requested = requestArg(request, "value").toInt();
    const uint8_t newBrightness = static_cast<uint8_t>(constrain(requested, 1, brightnessCap));
    if (newBrightness != currentBrightness) {
      currentBrightness = newBrightness;
      FastLED.setBrightness(currentBrightness);
    }
    displayEnabled = true;
    saveSettings();
  }
  request->send(200, "text/plain", "OK");
}

void setDisplayEnabled(bool enabled) {
  displayEnabled = enabled;
  if (!displayEnabled) FastLED.clear(true);
  saveSettings();
}

void handleDisplayPower(AsyncWebServerRequest *request) {
  if (requestHasArg(request, "value")) {
    const String requested = requestArg(request, "value");
    setDisplayEnabled(requested == "on" || requested == "1");
  } else {
    setDisplayEnabled(!displayEnabled);
  }
  request->send(200, "text/plain", displayEnabled ? "Display on" : "Display off");
}

// Forward declaration for the additive v1.4.0 status fields.
String statusExtraJson();

String statusJson() {
  uint32_t pickerRgb = savedModeColorEnabled[currentMode] ? savedModeColors[currentMode] : 0x5AFF96;
  if (!savedModeColorEnabled[currentMode]) {
    switch (currentMode) {
      case 1: pickerRgb = 0xFF1812; break;
      case 2: pickerRgb = 0x23E6BE; break;
      case 3: pickerRgb = 0xD22DFF; break;
      case 4: pickerRgb = 0xFF7D12; break;
      case 5: pickerRgb = 0xD22DFF; break;
      case 6: pickerRgb = 0x00C864; break;
      case 7: pickerRgb = 0x2878FF; break;
      case 8: pickerRgb = 0x808080; break;
      case 9: pickerRgb = 0x00FF46; break;
      case 10: pickerRgb = 0xFF3250; break;
      case 11: pickerRgb = 0xC8C8C8; break;
      case 12: pickerRgb = 0xFF6400; break;
      case 13: pickerRgb = 0xD22DFF; break;
      default: break;
    }
  }
  char colorText[7];
  snprintf(colorText, sizeof(colorText), "%02x%02x%02x",
           static_cast<unsigned int>((pickerRgb >> 16) & 0xFF),
           static_cast<unsigned int>((pickerRgb >> 8) & 0xFF),
           static_cast<unsigned int>(pickerRgb & 0xFF));
  String json = "{\"mode\":" + String(currentMode) +
                ",\"brightness\":" + String(currentBrightness) +
                ",\"cap\":" + String(brightnessCap) +
                ",\"sound\":" + String(soundLevel) +
                ",\"display\":" + String(displayEnabled ? "true" : "false") +
                ",\"color\":\"#" + String(colorText) + "\"" +
                ",\"soundFault\":" + String(micFault ? "true" : "false") +
                ",\"imu\":" + String(imuReady ? "true" : "false") +
                ",\"roll\":" + String(rollDegrees, 1) +
                ",\"glitch\":" + String(tiltOverride ? "true" : "false") +
                ",\"batteryReady\":" + String(batteryReady ? "true" : "false") +
                ",\"battery\":" + String(batteryVoltage, 2) +
                ",\"batteryPercent\":" + String(batteryPercent, 0) +
                ",\"batteryScale\":" + String(batteryScale, 3) +
                ",\"tiltEnter\":" + String(tiltEnterDegrees, 1) +
                ",\"tiltExit\":" + String(tiltExitDegrees, 1) +
                ",\"micGate\":" + String(micNoiseGate, 0) +
                ",\"micScale\":" + String(micFullScale, 0) +
                ",\"blink\":" + String(blinkIntervalMs) +
                ",\"sta\":" + String(WiFi.status() == WL_CONNECTED ? "true" : "false") +
                ",\"mqtt\":" + String(mqttClient.connected() ? "true" : "false") +
                ",\"fps\":" + String(framesPerSecond) +
                ",\"uptime\":" + String((millis() - bootAt) / 1000) +
                ",\"version\":\"" + FIRMWARE_VERSION_TEXT + "\"}" +
                statusExtraJson();
  return json;
}

constexpr char RELEASE_VERSION_TEXT[] = "1.5.1";

String statusExtraJson() {
  String extra = String(",\"autoCycle\":") + (autoCycleEnabled ? "true" : "false") +
                 ",\"cycleMs\":" + String(autoCycleIntervalMs) +
                 ",\"night\":" + String(nightModeEnabled ? "true" : "false") +
                 ",\"nightCap\":" + String(nightBrightnessCap) +
                 ",\"boots\":" + String(bootCount) +
                 ",\"gesture\":" + String(gestureEnabled ? "true" : "false") +
                 ",\"scrollText\":\"" + String(scrollTextEnabled ? scrollText : "") + "\"" +
                 ",\"release\":\"" + RELEASE_VERSION_TEXT + "\"";
  return extra;
}

void handleStatus(AsyncWebServerRequest *request) {
  request->send(200, "application/json", statusJson());
}

void handleSettings(AsyncWebServerRequest *request) {
  if (requestHasArg(request, "cap")) {
    brightnessCap = static_cast<uint8_t>(constrain(requestArg(request, "cap").toInt(), 1, HARD_BRIGHTNESS_LIMIT));
    currentBrightness = min(currentBrightness, brightnessCap);
    FastLED.setBrightness(currentBrightness);
  }
  if (requestHasArg(request, "tilt")) tiltEnterDegrees = constrain(requestArg(request, "tilt").toFloat(), 10.0f, 80.0f);
  if (requestHasArg(request, "hysteresis")) {
    const float hysteresis = constrain(requestArg(request, "hysteresis").toFloat(), 5.0f, 40.0f);
    tiltExitDegrees = max(5.0f, tiltEnterDegrees - hysteresis);
  }
  if (requestHasArg(request, "micGate")) micNoiseGate = constrain(requestArg(request, "micGate").toFloat(), 0.0f, 1500.0f);
  if (requestHasArg(request, "micScale")) {
    micFullScale = constrain(requestArg(request, "micScale").toFloat(), micNoiseGate + 1.0f, 4095.0f);
  }
  if (requestHasArg(request, "blink")) blinkIntervalMs = constrain(requestArg(request, "blink").toInt(), 1000, 15000);
  if (requestHasArg(request, "color")) {
    unsigned int red = 0, green = 0, blue = 0;
    if (sscanf(requestArg(request, "color").c_str(), "%02x%02x%02x", &red, &green, &blue) == 3) {
      savedModeColors[currentMode] = (red << 16) | (green << 8) | blue;
      savedModeColorEnabled[currentMode] = true;
    }
  }
  if (requestHasArg(request, "batteryReference")) {
    const float reference = requestArg(request, "batteryReference").toFloat();
    if (!batteryReady || !isfinite(reference) || reference < 3.8f || reference > 6.2f) {
      request->send(400, "text/plain", "Need a valid multimeter reading from 3.8 to 6.2 V");
      return;
    }
    batteryScale = constrain(batteryScale * reference / batteryVoltage, 0.5f, 1.5f);
    batteryVoltage = reference;
    batteryPercent = constrain((batteryVoltage - BATTERY_EMPTY_V) *
                               (100.0f / (BATTERY_FULL_V - BATTERY_EMPTY_V)), 0.0f, 100.0f);
  }
  if (requestHasArg(request, "autoCycle")) {
    autoCycleEnabled = requestArg(request, "autoCycle") == "1";
    lastAutoCycleAt = millis();
  }
  if (requestHasArg(request, "cycleMs")) {
    autoCycleIntervalMs = constrain(static_cast<uint32_t>(requestArg(request, "cycleMs").toInt()),
                                    MIN_AUTO_CYCLE_MS, MAX_AUTO_CYCLE_MS);
    lastAutoCycleAt = millis();
  }
  if (requestHasArg(request, "night")) nightModeEnabled = requestArg(request, "night") == "1";
  if (requestHasArg(request, "nightCap")) {
    nightBrightnessCap = static_cast<uint8_t>(constrain(requestArg(request, "nightCap").toInt(), 1, 70));
  }
  saveSettings();
  request->send(200, "text/plain", "OK");
}

void handleCalibrate(AsyncWebServerRequest *request) {
  if (!imuReady) {
    request->send(503, "text/plain", "MPU-6500 unavailable");
    return;
  }
  rollZero = rawRollDegrees;
  rollDegrees = 0.0f;
  tiltOverride = false;
  saveSettings();
  request->send(200, "text/plain", "Upright position saved");
}

void handlePreset(AsyncWebServerRequest *request) {
  if (!requestHasArg(request, "slot") || !requestHasArg(request, "action")) {
    request->send(400, "text/plain", "Missing preset slot or action");
    return;
  }
  const uint8_t slot = static_cast<uint8_t>(constrain(requestArg(request, "slot").toInt(), 1, 5));
  const String prefix = "p" + String(slot);
  if (requestArg(request, "action") == "save") {
    preferences.putUChar((prefix + "mode").c_str(), currentMode);
    preferences.putUChar((prefix + "bright").c_str(), currentBrightness);
    preferences.putUChar((prefix + "cap").c_str(), brightnessCap);
    preferences.putUInt((prefix + "color").c_str(), savedModeColors[currentMode]);
    preferences.putBool((prefix + "colorOn").c_str(), savedModeColorEnabled[currentMode]);
    preferences.putBool((prefix + "valid").c_str(), true);
    request->send(200, "text/plain", "Preset saved");
    return;
  }
  if (!preferences.getBool((prefix + "valid").c_str(), false)) {
    request->send(404, "text/plain", "Preset is empty");
    return;
  }
  currentMode = preferences.getUChar((prefix + "mode").c_str(), 0) % MODE_COUNT;
  brightnessCap = static_cast<uint8_t>(constrain(preferences.getUChar((prefix + "cap").c_str(), HARD_BRIGHTNESS_LIMIT), 1, HARD_BRIGHTNESS_LIMIT));
  currentBrightness = static_cast<uint8_t>(constrain(preferences.getUChar((prefix + "bright").c_str(), DEFAULT_BRIGHTNESS), 1, brightnessCap));
  savedModeColors[currentMode] = preferences.getUInt((prefix + "color").c_str(), savedModeColors[currentMode]);
  savedModeColorEnabled[currentMode] = preferences.getBool((prefix + "colorOn").c_str(), false);
  FastLED.setBrightness(currentBrightness);
  saveSettings();
  request->send(200, "text/plain", "Preset loaded");
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

void handleFace(AsyncWebServerRequest *request) {
  if (requestHasArg(request, "reset")) {
    customEyePixelsEnabled = false;
    saveSettings();
    request->send(200, "text/plain", "Animated eyes enabled");
    return;
  }
  const String pixels = requestArg(request, "pixels");
  if (pixels.length() != 128 * 6) {
    request->send(400, "text/plain", "Send exactly 128 six-digit RGB colors");
    return;
  }
  for (uint16_t pixel = 0; pixel < 128; ++pixel) {
    uint32_t rgb = 0;
    for (uint8_t digit = 0; digit < 6; ++digit) {
      const int value = hexDigit(pixels[pixel * 6 + digit]);
      if (value < 0) {
        request->send(400, "text/plain", "Invalid RGB hex data");
        return;
      }
      rgb = (rgb << 4) | static_cast<uint32_t>(value);
    }
    customEyePixels[pixel] = rgb;
  }
  customEyePixelsEnabled = true;
  saveSettings();
  request->send(200, "text/plain", "Pixel face saved");
}

void handleFaceRead(AsyncWebServerRequest *request) {
  String response;
  response.reserve(800);
  response = String("{\"enabled\":") + (customEyePixelsEnabled ? "true" : "false") + ",\"pixels\":\"";
  char colorText[7];
  for (uint16_t pixel = 0; pixel < 128; ++pixel) {
    const uint32_t rgb = customEyePixels[pixel];
    snprintf(colorText, sizeof(colorText), "%02x%02x%02x",
         static_cast<unsigned int>((rgb >> 16) & 0xFF),
         static_cast<unsigned int>((rgb >> 8) & 0xFF),
         static_cast<unsigned int>(rgb & 0xFF));
    response += colorText;
  }
  response += "\"}";
  request->send(200, "application/json", response);
}

void handleFaceFileUpload(AsyncWebServerRequest *request, const String &filename,
                          size_t index, uint8_t *data, size_t length, bool final) {
  (void)request;
  (void)filename;
  if (index == 0) {
    faceUploadLength = 0;
    faceUploadValid = true;
    faceUploadComplete = false;
  }
  if (index != faceUploadLength || faceUploadLength + length > sizeof(faceUploadBuffer)) {
    faceUploadValid = false;
    return;
  }
  memcpy(faceUploadBuffer + faceUploadLength, data, length);
  faceUploadLength += length;
  if (!final) return;

  uint16_t pixel = 0;
  uint8_t channelDigits = 0;
  uint32_t rgb = 0;
  for (size_t byteIndex = 0; byteIndex < faceUploadLength; ++byteIndex) {
    const char value = static_cast<char>(faceUploadBuffer[byteIndex]);
    if (value == ' ' || value == '\t' || value == '\r' || value == '\n' || value == ',') continue;
    const int digit = hexDigit(value);
    if (digit < 0 || pixel >= 128) {
      faceUploadValid = false;
      break;
    }
    rgb = (rgb << 4) | static_cast<uint32_t>(digit);
    if (++channelDigits == 6) {
      faceUploadPixels[pixel++] = rgb;
      channelDigits = 0;
      rgb = 0;
    }
  }
  faceUploadComplete = true;
  faceUploadValid = faceUploadValid && pixel == 128 && channelDigits == 0;
  if (faceUploadValid) {
    memcpy(customEyePixels, faceUploadPixels, sizeof(customEyePixels));
    customEyePixelsEnabled = true;
    saveSettings();
  }
}

void handleFaceFileComplete(AsyncWebServerRequest *request) {
  if (!faceUploadComplete || !faceUploadValid) {
    request->send(400, "text/plain", "Upload a text file containing exactly 128 six-digit RGB colors");
    return;
  }
  request->send(200, "text/plain", "Pixel face uploaded and saved");
}

void handleScrollText(AsyncWebServerRequest *request) {
  if (requestHasArg(request, "clear")) {
    scrollTextEnabled = false;
    scrollTextLength = 0;
    scrollPosition = 0;
    request->send(200, "text/plain", "Scrolling text stopped");
    return;
  }
  if (requestHasArg(request, "text")) {
    String text = requestArg(request, "text");
    text.trim();
    if (text.length() == 0) {
      scrollTextEnabled = false;
      scrollTextLength = 0;
      scrollPosition = 0;
      request->send(200, "text/plain", "Scrolling text stopped");
      return;
    }
    if (text.length() > 120) text = text.substring(0, 120);
    text.toCharArray(scrollText, sizeof(scrollText));
    scrollTextLength = text.length();
    scrollTextEnabled = true;
    scrollPosition = 16; // Start off-screen to the right
    if (requestHasArg(request, "color")) {
      unsigned int red = 0, green = 0, blue = 0;
      if (sscanf(requestArg(request, "color").c_str(), "%02x%02x%02x", &red, &green, &blue) == 3) {
        scrollTextColor = (red << 16) | (green << 8) | blue;
      }
    }
    if (requestHasArg(request, "speed")) {
      const uint32_t newSpeed = static_cast<uint32_t>(requestArg(request, "speed").toInt());
      // Store speed in a global or use directly - for now just use it for step timing
      // We'll use a fixed SCROLL_STEP_MS but could make it configurable
      (void)newSpeed; // Suppress unused warning
    }
    request->send(200, "text/plain", "Scrolling text started");
    return;
  }
  request->send(400, "text/plain", "Missing text parameter");
}

void handleGestureToggle(AsyncWebServerRequest *request) {
  gestureEnabled = !gestureEnabled;
  lastGestureAt = millis();
  lastRollForGesture = rollDegrees;
  request->send(200, "text/plain", gestureEnabled ? "Gesture control enabled" : "Gesture control disabled");
}

void handleSleep(AsyncWebServerRequest *request) {
  request->send(200, "text/plain", "Going to sleep; press the mode button to wake");
  sleepAt = millis() + 300;
}

void handleReboot(AsyncWebServerRequest *request) {
  request->send(200, "text/plain", "Rebooting");
  restartAt = millis() + 500;
}

void handleUpdateUpload(AsyncWebServerRequest *request, const String &filename,
                        size_t index, uint8_t *data, size_t length, bool final) {
  (void)filename;
  if (index == 0) {
    updateAuthorized = request->authenticate("admin", MASK_OTA_PASSWORD);
    if (updateAuthorized && !Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
  }
  if (!updateAuthorized) return;
  if (length > 0 && Update.write(data, length) != length) Update.printError(Serial);
  if (final && !Update.end(true)) Update.printError(Serial);
}

void handleUpdateComplete(AsyncWebServerRequest *request) {
  if (!request->authenticate("admin", MASK_OTA_PASSWORD)) {
    request->requestAuthentication();
    return;
  }
  if (!updateAuthorized || Update.hasError()) {
    request->send(500, "text/plain", "Firmware update failed");
    return;
  }
  request->send(200, "text/plain", "Update complete; rebooting");
  restartAt = millis() + 500;
}

void handleCaptivePortal(AsyncWebServerRequest *request) {
  request->redirect(String("http://") + WiFi.softAPIP().toString() + "/");
}

void handleMqttMessage(char *topic, uint8_t *payload, unsigned int length) {
  if (strcmp(topic, "programmable-led-mask/command") != 0 || length > 32) return;
  String command;
  for (unsigned int index = 0; index < length; ++index) command += static_cast<char>(payload[index]);
  if (command.startsWith("mode:")) {
    const int requested = command.substring(5).toInt();
    if (requested >= 0 && requested < MODE_COUNT) pendingMqttMode = requested;
  } else if (command.startsWith("brightness:")) {
    pendingMqttBrightness = command.substring(11).toInt();
  } else if (command == "power:on") {
    pendingMqttDisplay = 1;
  } else if (command == "power:off") {
    pendingMqttDisplay = 0;
  }
}

void publishHaSensor(const char *objectId, const char *name, const char *valueTemplate,
                     const char *unit, const char *deviceClass) {
  const String topic = String("homeassistant/sensor/programmable_led_mask/") + objectId + "/config";
  String config = String("{\"name\":\"") + name +
                  "\",\"unique_id\":\"programmable_led_mask_" + objectId +
                  "\",\"state_topic\":\"programmable-led-mask/status\",\"value_template\":\"{{ " + valueTemplate + " }}\"";
  if (unit && unit[0]) config += String(",\"unit_of_measurement\":\"") + unit + "\"";
  if (deviceClass && deviceClass[0]) config += String(",\"device_class\":\"") + deviceClass + "\"";
  config += ",\"device\":{\"identifiers\":[\"programmable_led_mask\"],\"name\":\"Programmable LED Mask\",\"manufacturer\":\"biznawork25-cyber\",\"model\":\"ESP32 LED mask\"}}";
  mqttClient.publish(topic.c_str(), config.c_str(), true);
}

void publishHaDiscovery() {
  publishHaSensor("battery_voltage", "Battery voltage", "value_json.battery", "V", "voltage");
  publishHaSensor("battery_percent", "Battery estimate", "value_json.batteryPercent", "%", "battery");
  publishHaSensor("sound_level", "Sound level", "(value_json.sound * 100 / 255) | round(0)", "%", "");
  publishHaSensor("head_roll", "Head roll", "value_json.roll", "°", "" );
  publishHaSensor("render_fps", "Render FPS", "value_json.fps", "fps", "" );
  publishHaSensor("firmware", "Firmware version", "value_json.version", "", "" );

  const char *modeConfig =
      "{\"name\":\"Expression\",\"unique_id\":\"programmable_led_mask_mode\","
      "\"state_topic\":\"programmable-led-mask/status\","
      "\"value_template\":\"{{ ['Friendly','Angry','Scanner','Neon pulse','Spooky','Spectrum','Happy','Sad','Dead'][value_json.mode] }}\","
      "\"command_topic\":\"programmable-led-mask/command\","
      "\"command_template\":\"mode:{{ ['Friendly','Angry','Scanner','Neon pulse','Spooky','Spectrum','Happy','Sad','Dead'].index(value) }}\","
      "\"options\":[\"Friendly\",\"Angry\",\"Scanner\",\"Neon pulse\",\"Spooky\",\"Spectrum\",\"Happy\",\"Sad\",\"Dead\"],"
      "\"device\":{\"identifiers\":[\"programmable_led_mask\"],\"name\":\"Programmable LED Mask\",\"manufacturer\":\"biznawork25-cyber\"}}";
  mqttClient.publish("homeassistant/select/programmable_led_mask/mode/config", modeConfig, true);

  const char *brightnessConfig =
      "{\"name\":\"Brightness\",\"unique_id\":\"programmable_led_mask_brightness\","
      "\"state_topic\":\"programmable-led-mask/status\",\"value_template\":\"{{ value_json.brightness }}\","
      "\"command_topic\":\"programmable-led-mask/command\",\"command_template\":\"brightness:{{ value | int }}\","
      "\"min\":1,\"max\":70,\"step\":1,\"mode\":\"slider\","
      "\"device\":{\"identifiers\":[\"programmable_led_mask\"],\"name\":\"Programmable LED Mask\",\"manufacturer\":\"biznawork25-cyber\"}}";
  mqttClient.publish("homeassistant/number/programmable_led_mask/brightness/config", brightnessConfig, true);

  const char *displayConfig =
      "{\"name\":\"Display power\",\"unique_id\":\"programmable_led_mask_display_power\","
      "\"state_topic\":\"programmable-led-mask/status\","
      "\"value_template\":\"{{ 'ON' if value_json.display else 'OFF' }}\","
      "\"command_topic\":\"programmable-led-mask/command\","
      "\"payload_on\":\"power:on\",\"payload_off\":\"power:off\",\"state_on\":\"ON\",\"state_off\":\"OFF\","
      "\"device\":{\"identifiers\":[\"programmable_led_mask\"],\"name\":\"Programmable LED Mask\",\"manufacturer\":\"biznawork25-cyber\"}}";
  mqttClient.publish("homeassistant/switch/programmable_led_mask/display_power/config", displayConfig, true);
}

void maintainMqtt(uint32_t now) {
  if (strlen(MQTT_HOST) == 0 || WiFi.status() != WL_CONNECTED) return;
  if (!mqttClient.connected() && now - lastMqttAttemptAt >= 15000) {
    lastMqttAttemptAt = now;
    const String clientId = "led-mask-" + String(static_cast<uint32_t>(ESP.getEfuseMac()), HEX);
    bool connected;
    if (strlen(MQTT_USER) > 0) connected = mqttClient.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD);
    else connected = mqttClient.connect(clientId.c_str());
    if (connected) {
      mqttClient.subscribe("programmable-led-mask/command");
      publishHaDiscovery();
    }
  }
  if (mqttClient.connected()) {
    mqttClient.loop();
    if (now - lastMqttPublishAt >= 1000) {
      lastMqttPublishAt = now;
      const String payload = statusJson();
      mqttClient.publish("programmable-led-mask/status", payload.c_str(), false);
    }
  }
}

void mqttTask(void *parameter) {
  (void)parameter;
  for (;;) {
    maintainMqtt(millis());
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void onWebSocketEvent(uint8_t client, WStype_t type, uint8_t *payload, size_t length) {
  (void)payload;
  (void)length;
  if (type == WStype_CONNECTED) {
    String initialStatus = statusJson();
    webSocket.sendTXT(client, initialStatus);
  }
}

void updateStatusLed(uint32_t now) {
  const bool errorState = !imuReady || micFault;
  const uint32_t interval = errorState ? 120 : (WiFi.status() == WL_CONNECTED ? 0 : 700);
  if (interval == 0) {
    statusLedState = HIGH;
  } else if (now - lastStatusLedAt >= interval) {
    lastStatusLedAt = now;
    statusLedState = !statusLedState;
  }
  digitalWrite(STATUS_LED_PIN, statusLedState);
}

void setupPhoneControl() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  if (!WiFi.softAP(MASK_AP_SSID, MASK_AP_PASSWORD)) {
    Serial.println("Could not start Wi-Fi access point");
  }
  dnsServer.start(53, "*", WiFi.softAPIP());
  if (strlen(WIFI_STA_SSID_1) > 0) wifiMulti.addAP(WIFI_STA_SSID_1, WIFI_STA_PASSWORD_1);
  if (strlen(WIFI_STA_SSID_2) > 0) wifiMulti.addAP(WIFI_STA_SSID_2, WIFI_STA_PASSWORD_2);
  if (strlen(WIFI_STA_SSID_3) > 0) wifiMulti.addAP(WIFI_STA_SSID_3, WIFI_STA_PASSWORD_3);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/mode", HTTP_GET, handleMode);
  server.on("/brightness", HTTP_GET, handleBrightness);
  server.on("/display", HTTP_POST, handleDisplayPower);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/settings", HTTP_POST, handleSettings);
  server.on("/calibrate", HTTP_POST, handleCalibrate);
  server.on("/preset", HTTP_GET, handlePreset);
  server.on("/face", HTTP_POST, handleFace);
  server.on("/face", HTTP_GET, handleFaceRead);
  server.on("/facefile", HTTP_POST, handleFaceFileComplete, handleFaceFileUpload);
  server.on("/facefile", HTTP_POST, handleFaceFileComplete, handleFaceFileUpload);
  server.on("/scroll", HTTP_POST, handleScrollText);
  server.on("/gesture", HTTP_POST, handleGestureToggle);
  server.on("/sleep", HTTP_POST, handleSleep);
  server.on("/reboot", HTTP_POST, handleReboot);
  server.on("/update", HTTP_POST, handleUpdateComplete, handleUpdateUpload);
  server.onNotFound(handleCaptivePortal);
  server.begin();
  webSocket.begin();
  webSocket.onEvent(onWebSocketEvent);
  MDNS.begin("halloweenmask");
  ArduinoOTA.setHostname("halloweenmask");
  ArduinoOTA.setPassword(MASK_OTA_PASSWORD);
  ArduinoOTA.begin();
  otaReady = true;
  if (strlen(MQTT_HOST) > 0) {
    mqttClient.setServer(MQTT_HOST, MQTT_PORT);
    mqttClient.setCallback(handleMqttMessage);
    mqttClient.setSocketTimeout(1);
    mqttClient.setBufferSize(1024);
    xTaskCreatePinnedToCore(mqttTask, "mask-mqtt", 6144, nullptr, 1, nullptr, 0);
  }
  Serial.print("Phone control: connect to ");
  Serial.print(MASK_AP_SSID);
  Serial.print(" and open http://");
  Serial.println(WiFi.softAPIP());
  Serial.println("Also available at http://halloweenmask.local");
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
    uint8_t identity = 0;
    if (!readImuBytes(address, 0x75, &identity, 1) || identity != 0x70) continue;
    if (writeImuRegister(address, 0x6B, 0x00) &&  // Exit sleep
        writeImuRegister(address, 0x1C, 0x00)) {  // Accelerometer +/-2 g
      imuAddress = address;
      return true;
    }
  }
  return false;
}

void setRemoteMode(uint8_t requestedMode) {
  if (requestedMode >= MODE_COUNT) return;
  currentMode = requestedMode;
  displayEnabled = true;
  saveSettings();
}

void readIrRemote() {
  if (!IrReceiver.decode()) return;
  const IRData decoded = IrReceiver.decodedIRData;
  if (decoded.protocol == NEC && !(decoded.flags & IRDATA_FLAGS_IS_REPEAT)) {
    const uint8_t command = decoded.command;
    if (command == 0xA2) {
      setDisplayEnabled(!displayEnabled);
    } else if (displayEnabled) {
      switch (command) {
        case 0x68: setRemoteMode(0); break;
        case 0x30: setRemoteMode(1); break;
        case 0x18: setRemoteMode(6); break;
        case 0x7A: setRemoteMode(7); break;
        case 0x10: setRemoteMode(3); break;
        case 0x38: setRemoteMode(5); break;
        case 0x5A: setRemoteMode(2); break;
        case 0x42: setRemoteMode(8); break;
        case 0x4A: setRemoteMode(4); break;
        case 0x98: setRemoteMode((currentMode + 1) % MODE_COUNT); break;
        case 0xA8: setRemoteMode((currentMode + MODE_COUNT - 1) % MODE_COUNT); break;
        default: break;
      }
    }
  }
  IrReceiver.resume();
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
      buttonDownAt = now;
      factoryResetHandled = false;
      currentMode = (currentMode + 1) % MODE_COUNT;
      displayEnabled = true;
      saveSettings();
    } else {
      buttonDownAt = 0;
      factoryResetHandled = false;
    }
  }
  if (buttonStableState == LOW && !factoryResetHandled &&
      now - buttonDownAt >= FACTORY_RESET_HOLD_MS) {
    factoryResetHandled = true;
    if (preferencesReady) preferences.clear();
    Serial.println("Factory reset requested; rebooting with defaults");
    ESP.restart();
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
    if (sample <= 4.0f || sample >= 4091.0f) {
      if (micRailSince == 0) micRailSince = now;
      if (now - micRailSince >= 1000) micFault = true;
    } else {
      micRailSince = 0;
      micFault = false;
    }
    if (!micBaselineReady) {
      micBaseline = sample;
      micBaselineReady = true;
    } else {
      const float deviation = fabsf(sample - micBaseline);
      const float smoothing = deviation > micEnvelope ? 0.35f : 0.08f;
      micEnvelope += (deviation - micEnvelope) * smoothing;
      micBaseline += (sample - micBaseline) * 0.002f;
    }

    const float scaledLevel = (micEnvelope - micNoiseGate) *
                  (255.0f / (micFullScale - micNoiseGate));
    soundLevel = scaledLevel <= 0.0f ? 0 :
                 scaledLevel >= 255.0f ? 255 : static_cast<uint8_t>(scaledLevel);
    if (digitalSoundDetected && soundLevel < 70) soundLevel = 70;
  } else if (digitalSoundDetected) {
    soundLevel = 180;
  } else if (now >= soundUntil && !USE_ANALOG_SOUND) {
    soundLevel = 0;
  }

  if (micFault) {
    const bool fallbackTrigger = digitalRead(SOUND_PIN) == SOUND_ACTIVE_LEVEL;
    soundLevel = fallbackTrigger ? 180 : 0;
  }

  if (now - lastBatteryReadAt >= BATTERY_SAMPLE_INTERVAL_MS) {
    lastBatteryReadAt = now;
    const float measured = analogReadMilliVolts(BATTERY_SENSE_PIN) *
                 BATTERY_DIVIDER_RATIO * batteryScale / 1000.0f;
    if (measured >= 2.5f && measured <= 7.0f) {
      batteryVoltage = batteryReady ? batteryVoltage * 0.75f + measured * 0.25f : measured;
      batteryReady = true;
      batteryPercent = constrain((batteryVoltage - BATTERY_EMPTY_V) *
                                 (100.0f / (BATTERY_FULL_V - BATTERY_EMPTY_V)), 0.0f, 100.0f);
      const uint8_t safeBrightness = batteryVoltage < BATTERY_CRITICAL_V ?
                                     min<uint8_t>(currentBrightness, 12) : currentBrightness;
      FastLED.setBrightness(safeBrightness);
    }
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
  rawRollDegrees = atan2f(static_cast<float>(accelY), static_cast<float>(accelZ)) * 180.0f / PI;
  rollDegrees = rawRollDegrees - rollZero;
  const float sidewaysTilt = fabsf(rollDegrees);
  if (!tiltOverride && sidewaysTilt >= tiltEnterDegrees) tiltOverride = true;
  if (tiltOverride && sidewaysTilt <= tiltExitDegrees) tiltOverride = false;
}

void scheduleNextBlink(uint32_t now) {
  nextBlinkAt = now + blinkIntervalMs + random(0, 800);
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
        } else if (currentMode == 5) {
          const bool rainbowEye = y >= 1 && y <= 6 && x >= 1 && x <= 6;
          if (rainbowEye) {
            const uint8_t hue = static_cast<uint8_t>(now / 10 + x * 15 + y * 18);
            pixel = CHSV(hue, 240, 255);
          }
        } else if (currentMode == 6) {
          const bool happyArc = (y == 2 && (x == 3 || x == 4)) ||
                                (y == 3 && (x == 2 || x == 5)) ||
                                (y == 4 && (x == 1 || x == 6));
          if (happyArc) pixel = color;
        } else if (currentMode == 7) {
          const bool sadArc = (y == 2 && (x == 1 || x == 6)) ||
                              (y == 3 && (x == 2 || x == 5)) ||
                              (y == 4 && (x == 3 || x == 4));
          if (sadArc) pixel = color;
        } else if (currentMode == 8) {
          const bool deadCross = x >= 1 && x <= 6 && y >= 1 && y <= 6 &&
                                 (x == y || x + y == 7);
          if (deadCross) pixel = color;
        } else if (currentMode == 9) {
          // Matrix rain - falling green characters
          const uint8_t col = x;
          const uint8_t row = y;
          const uint32_t seed = (static_cast<uint32_t>(col) * 1315423911u) ^ (static_cast<uint32_t>(row) * 2654435761u) ^ (now / 80);
          const uint8_t head = static_cast<uint8_t>((seed * 1664525u + 1013904223u) % 8);
          const uint8_t trail = static_cast<uint8_t>((seed * 1664525u + 1013904223u) >> 8) % 4;
          if (row <= head) {
            const uint8_t dist = head - row;
            if (dist == 0) {
              pixel = CRGB(180, 255, 180); // Bright head
            } else if (dist <= trail) {
              pixel = color;
              pixel.nscale8(255 - dist * 50);
            }
          }
        } else if (currentMode == 10) {
          // Heartbeat - pulsing heart shape
          const float phase = fmodf(now / 400.0f, 2.0f * PI);
          const float scale = 0.7f + 0.5f * sinf(phase) + 0.3f * sinf(3 * phase);
          const bool heartShape = (y == 2 && (x == 2 || x == 3 || x == 4 || x == 5)) ||
                                  (y == 3 && x >= 1 && x <= 6) ||
                                  (y == 4 && x >= 1 && x <= 6) ||
                                  (y == 5 && x >= 2 && x <= 5) ||
                                  (y == 6 && (x == 3 || x == 4));
          if (heartShape) {
            pixel = color;
            pixel.nscale8(static_cast<uint8_t>(180 + 75 * scale));
          }
        } else if (currentMode == 11) {
          // Skeleton - skull and crossbones style
          const bool skull = (y >= 1 && y <= 5 && x >= 1 && x <= 6 &&
                             !(y == 1 && (x == 1 || x == 6)) &&
                             !(y == 2 && x == 1) &&
                             !(y == 2 && x == 6));
          const bool eyes = (y == 2 && (x == 2 || x == 5));
          const bool nose = (y == 3 && (x == 3 || x == 4));
          const bool teeth = (y == 5 && (x == 2 || x == 3 || x == 4 || x == 5));
          if (skull) pixel = color;
          if (eyes || nose) pixel = CRGB(20, 10, 0);
          if (teeth) pixel = CRGB(220, 210, 180);
        } else if (currentMode == 12) {
          // Holiday - twinkling lights and snowflakes
          const uint8_t twinkle = static_cast<uint8_t>((now / 50 + x * 7 + y * 11) % 16);
          const bool snowflake = (twinkle < 2);
          const bool light = (y >= 2 && y <= 5 && x >= 2 && x <= 5 &&
                             ((x + y + now / 200) % 4 == 0));
          if (snowflake) {
            pixel = CRGB(200, 230, 255);
            pixel.nscale8(180 + (twinkle * 30));
          } else if (light) {
            const uint8_t hue = static_cast<uint8_t>((now / 100 + x * 20 + y * 30) % 255);
            pixel = CHSV(hue, 200, 255);
          }
        } else if (currentMode == 13) {
          // Party - disco ball effect with strobe
          const uint8_t strobe = static_cast<uint8_t>((now / 30) % 8);
          const uint8_t ring = static_cast<uint8_t>((centerDistance + now / 80) % 8);
          if (strobe < 2) {
            // Strobe flash
            pixel = CHSV(static_cast<uint8_t>(now / 4 + x * 20 + y * 25), 255, 255);
          } else if (ring < 3) {
            // Rotating rings
            pixel = color;
            pixel.nscale8(200 - ring * 40);
          }
        }
        leds[eyeLedIndex(eyeStart, x, y)] = pixel;
      }
    }
  }
}

void updateMouth(uint32_t now) {
  if (micFault && soundLevel == 0) {
    const uint8_t breathing = static_cast<uint8_t>(10 + 18 * (0.5f + 0.5f * sinf(now / 700.0f)));
    for (uint8_t x = 0; x < 8; ++x) {
      leds[MOUTH_START + x] = modeColor();
      leds[MOUTH_START + x].nscale8(breathing);
    }
    return;
  }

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

uint8_t effectiveBrightness() {
  uint8_t allowed = brightnessCap;
  if (nightModeEnabled) allowed = min(allowed, nightBrightnessCap);
  if (batteryReady && batteryVoltage < BATTERY_CRITICAL_V) allowed = min<uint8_t>(allowed, 12);
  return min(currentBrightness, allowed);
}

void updateAutoCycle(uint32_t now) {
  if (!autoCycleEnabled || !displayEnabled || tiltOverride) return;
  if (now - lastAutoCycleAt < autoCycleIntervalMs) return;
  lastAutoCycleAt = now;
  currentMode = (currentMode + 1) % MODE_COUNT;
  saveSettings();
}

// Simple 5x7 font for ASCII characters (subset for scrolling text)
// Each character is 5 pixels wide, 7 pixels tall
const uint8_t font5x7[][5] PROGMEM = {
  {0x00, 0x00, 0x00, 0x00, 0x00}, // 32 space
  {0x00, 0x00, 0x5F, 0x00, 0x00}, // 33 !
  {0x00, 0x07, 0x00, 0x07, 0x00}, // 34 "
  {0x14, 0x7F, 0x14, 0x7F, 0x14}, // 35 #
  {0x24, 0x2A, 0x7F, 0x2A, 0x12}, // 36 $
  {0x23, 0x13, 0x08, 0x64, 0x62}, // 37 %
  {0x36, 0x49, 0x55, 0x22, 0x50}, // 38 &
  {0x00, 0x05, 0x03, 0x00, 0x00}, // 39 '
  {0x00, 0x1C, 0x22, 0x41, 0x00}, // 40 (
  {0x00, 0x41, 0x22, 0x1C, 0x00}, // 41 )
  {0x14, 0x08, 0x3E, 0x08, 0x14}, // 42 *
  {0x08, 0x08, 0x3E, 0x08, 0x08}, // 43 +
  {0x00, 0x50, 0x30, 0x00, 0x00}, // 44 ,
  {0x08, 0x08, 0x08, 0x08, 0x08}, // 45 -
  {0x00, 0x60, 0x60, 0x00, 0x00}, // 46 .
  {0x20, 0x10, 0x08, 0x04, 0x02}, // 47 /
  {0x3E, 0x51, 0x49, 0x45, 0x3E}, // 48 0
  {0x00, 0x42, 0x7F, 0x40, 0x00}, // 49 1
  {0x42, 0x61, 0x51, 0x49, 0x46}, // 50 2
  {0x21, 0x41, 0x45, 0x4B, 0x31}, // 51 3
  {0x18, 0x14, 0x12, 0x7F, 0x10}, // 52 4
  {0x27, 0x45, 0x45, 0x45, 0x39}, // 53 5
  {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 54 6
  {0x01, 0x71, 0x09, 0x05, 0x03}, // 55 7
  {0x36, 0x49, 0x49, 0x49, 0x36}, // 56 8
  {0x06, 0x49, 0x49, 0x29, 0x1E}, // 57 9
  {0x00, 0x36, 0x36, 0x00, 0x00}, // 58 :
  {0x00, 0x56, 0x36, 0x00, 0x00}, // 59 ;
  {0x08, 0x14, 0x22, 0x41, 0x00}, // 60 <
  {0x14, 0x14, 0x14, 0x14, 0x14}, // 61 =
  {0x00, 0x41, 0x22, 0x14, 0x08}, // 62 >
  {0x02, 0x01, 0x51, 0x09, 0x06}, // 63 ?
  {0x32, 0x49, 0x79, 0x41, 0x3E}, // 64 @
  {0x7E, 0x11, 0x11, 0x11, 0x7E}, // 65 A
  {0x7F, 0x49, 0x49, 0x49, 0x36}, // 66 B
  {0x3E, 0x41, 0x41, 0x41, 0x22}, // 67 C
  {0x7F, 0x41, 0x41, 0x22, 0x1C}, // 68 D
  {0x7F, 0x49, 0x49, 0x49, 0x41}, // 69 E
  {0x7F, 0x09, 0x09, 0x09, 0x01}, // 70 F
  {0x3E, 0x41, 0x49, 0x49, 0x7A}, // 71 G
  {0x7F, 0x08, 0x08, 0x08, 0x7F}, // 72 H
  {0x00, 0x41, 0x7F, 0x41, 0x00}, // 73 I
  {0x20, 0x40, 0x41, 0x3F, 0x01}, // 74 J
  {0x7F, 0x08, 0x14, 0x22, 0x41}, // 75 K
  {0x7F, 0x40, 0x40, 0x40, 0x40}, // 76 L
  {0x7F, 0x02, 0x0C, 0x02, 0x7F}, // 77 M
  {0x7F, 0x04, 0x08, 0x10, 0x7F}, // 78 N
  {0x3E, 0x41, 0x41, 0x41, 0x3E}, // 79 O
  {0x7F, 0x09, 0x09, 0x09, 0x06}, // 80 P
  {0x3E, 0x41, 0x51, 0x21, 0x5E}, // 81 Q
  {0x7F, 0x09, 0x19, 0x29, 0x46}, // 82 R
  {0x46, 0x49, 0x49, 0x49, 0x31}, // 83 S
  {0x01, 0x01, 0x7F, 0x01, 0x01}, // 84 T
  {0x3F, 0x40, 0x40, 0x40, 0x3F}, // 85 U
  {0x1F, 0x20, 0x40, 0x20, 0x1F}, // 86 V
  {0x3F, 0x40, 0x38, 0x40, 0x3F}, // 87 W
  {0x63, 0x14, 0x08, 0x14, 0x63}, // 88 X
  {0x07, 0x08, 0x70, 0x08, 0x07}, // 89 Y
  {0x61, 0x51, 0x49, 0x45, 0x43}, // 90 Z
  {0x00, 0x7F, 0x41, 0x41, 0x00}, // 91 [
  {0x02, 0x04, 0x08, 0x10, 0x20}, // 92 \
  {0x00, 0x41, 0x41, 0x7F, 0x00}, // 93 ]
  {0x04, 0x02, 0x01, 0x02, 0x04}, // 94 ^
  {0x40, 0x40, 0x40, 0x40, 0x40}, // 95 _
  {0x00, 0x01, 0x02, 0x04, 0x00}, // 96 `
  {0x20, 0x54, 0x54, 0x54, 0x78}, // 97 a
  {0x7F, 0x48, 0x44, 0x44, 0x38}, // 98 b
  {0x38, 0x44, 0x44, 0x44, 0x20}, // 99 c
  {0x38, 0x44, 0x44, 0x48, 0x7F}, // 100 d
  {0x38, 0x54, 0x54, 0x54, 0x18}, // 101 e
  {0x08, 0x7E, 0x09, 0x01, 0x02}, // 102 f
  {0x0C, 0x52, 0x52, 0x52, 0x3E}, // 103 g
  {0x7F, 0x08, 0x04, 0x04, 0x78}, // 104 h
  {0x00, 0x44, 0x7D, 0x40, 0x00}, // 105 i
  {0x20, 0x40, 0x44, 0x3D, 0x00}, // 106 j
  {0x7F, 0x10, 0x28, 0x44, 0x00}, // 107 k
  {0x00, 0x41, 0x7F, 0x40, 0x00}, // 108 l
  {0x7C, 0x04, 0x18, 0x04, 0x78}, // 109 m
  {0x7C, 0x08, 0x04, 0x04, 0x78}, // 110 n
  {0x38, 0x44, 0x44, 0x44, 0x38}, // 111 o
  {0x7C, 0x14, 0x14, 0x14, 0x08}, // 112 p
  {0x08, 0x14, 0x14, 0x18, 0x7C}, // 113 q
  {0x7C, 0x08, 0x04, 0x04, 0x08}, // 114 r
  {0x48, 0x54, 0x54, 0x54, 0x20}, // 115 s
  {0x04, 0x3F, 0x44, 0x40, 0x20}, // 116 t
  {0x3C, 0x40, 0x40, 0x20, 0x7C}, // 117 u
  {0x1C, 0x20, 0x40, 0x20, 0x1C}, // 118 v
  {0x3C, 0x40, 0x30, 0x40, 0x3C}, // 119 w
  {0x44, 0x28, 0x10, 0x28, 0x44}, // 120 x
  {0x0C, 0x50, 0x50, 0x50, 0x3C}, // 121 y
  {0x44, 0x64, 0x54, 0x4C, 0x44}, // 122 z
  {0x00, 0x08, 0x36, 0x41, 0x00}, // 123 {
  {0x00, 0x00, 0x7F, 0x00, 0x00}, // 124 |
  {0x00, 0x41, 0x36, 0x08, 0x00}, // 125 }
  {0x10, 0x08, 0x08, 0x10, 0x08}, // 126 ~
};

// Emoji patterns (8x8) for common emojis
struct EmojiPattern {
  char code[5];
  uint64_t pattern;
};

// Common emoji patterns (8x8 bitmaps)
const uint64_t emojiHeart = 0x3C4299A581A5423CULL;
const uint64_t emojiSmile = 0x3C42A581A599423CULL;
const uint64_t emojiSad = 0x3C42A58199A5423CULL;
const uint64_t emojiStar = 0x183C7EFFFF7E3C18ULL;
const uint64_t emojiGhost = 0x3C7EFFFFDBFF2466ULL;
const uint64_t emojiSkull = 0x3C42D5DBDBD5423CULL;
const uint64_t emojiPumpkin = 0x3C7EFEDBFE7C3810ULL;
const uint64_t emojiTree = 0x183C7EFFFF7E3C18ULL;

void renderScrollText(uint32_t now) {
  if (!scrollTextEnabled || scrollTextLength == 0) return;

  // Step the scroll position
  if (now - lastScrollStepAt >= SCROLL_STEP_MS) {
    lastScrollStepAt = now;
    scrollPosition--;
    // Reset when text has fully scrolled off left
    const int totalWidth = scrollTextLength * 6; // 5 pixels + 1 space
    if (scrollPosition < -totalWidth) {
      scrollPosition = 16; // Restart from right
    }
  }

  const CRGB textColor = CRGB(
    (scrollTextColor >> 16) & 0xFF,
    (scrollTextColor >> 8) & 0xFF,
    scrollTextColor & 0xFF
  );

  // Render each character
  for (uint8_t charIdx = 0; charIdx < scrollTextLength; charIdx++) {
    const char c = scrollText[charIdx];
    const int charX = scrollPosition + charIdx * 6; // 5 + 1 spacing

    // Check if character is an emoji (simple detection for common ones)
    // For simplicity, we'll render ASCII chars; emoji would need UTF-8 parsing
    if (c >= 32 && c <= 126) {
      const uint8_t fontIdx = c - 32;
      for (uint8_t col = 0; col < 5; col++) {
        const uint8_t columnData = pgm_read_byte(&font5x7[fontIdx][col]);
        const int x = charX + col;
        if (x >= 0 && x < 16) { // 16 columns total (8 per eye)
          for (uint8_t row = 0; row < 7; row++) {
            if (columnData & (1 << row)) {
              const int y = row + 1; // Center vertically in 8 rows
              // Render on both eyes
              for (uint8_t eye = 0; eye < 2; eye++) {
                const uint16_t eyeStart = eye == 0 ? LEFT_EYE_START : RIGHT_EYE_START;
                const uint16_t ledIdx = eyeLedIndex(eyeStart, x % 8, y);
                if (ledIdx < LED_COUNT) {
                  leds[ledIdx] = textColor;
                }
              }
            }
          }
        }
      }
    }
  }
}

void checkGesture(uint32_t now) {
  if (!gestureEnabled || !imuReady) return;
  if (now - lastGestureAt < 800) return; // Debounce

  const float rollChange = rollDegrees - lastRollForGesture;
  if (fabsf(rollChange) > 25.0f) { // Significant tilt change
    if (rollChange > 0) {
      // Tilted right - next mode
      currentMode = (currentMode + 1) % MODE_COUNT;
    } else {
      // Tilted left - previous mode
      currentMode = (currentMode + MODE_COUNT - 1) % MODE_COUNT;
    }
    displayEnabled = true;
    lastGestureAt = now;
    lastRollForGesture = rollDegrees;
    saveSettings();
  } else {
    lastRollForGesture = rollDegrees;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(SOUND_PIN, INPUT_PULLUP);
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);
  analogReadResolution(12);
  IrReceiver.begin(IR_RECEIVE_PIN, DISABLE_LED_FEEDBACK);

  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, LED_COUNT);
  loadSettings();
  FastLED.setBrightness(currentBrightness);
  FastLED.clear(true);

  esp_task_wdt_config_t watchdogConfig = {
      .timeout_ms = 5000,
      .idle_core_mask = 0,
      .trigger_panic = true,
  };
  esp_err_t watchdogResult = esp_task_wdt_reconfigure(&watchdogConfig);
  if (watchdogResult == ESP_ERR_INVALID_STATE) watchdogResult = esp_task_wdt_init(&watchdogConfig);
  if (watchdogResult == ESP_OK && esp_task_wdt_status(NULL) == ESP_ERR_NOT_FOUND) {
    esp_task_wdt_add(NULL);
  }

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  imuReady = beginImu();
  Serial.println(imuReady ? "MPU-6500 ready" : "MPU-6500 not found; continuing without tilt override");

  randomSeed(esp_random());
  bootAt = millis();
  lastFrameCountAt = bootAt;
  scheduleNextBlink(millis());
  setupPhoneControl();
}

void loop() {
  const uint32_t now = millis();
  dnsServer.processNextRequest();
  webSocket.loop();
  if (otaReady) ArduinoOTA.handle();
  maintainMqtt(now);
  if (now - lastWifiCheckAt >= 5000) {
    lastWifiCheckAt = now;
    if (WiFi.status() != WL_CONNECTED &&
        (strlen(WIFI_STA_SSID_1) > 0 || strlen(WIFI_STA_SSID_2) > 0 || strlen(WIFI_STA_SSID_3) > 0)) {
      wifiMulti.run(1);
    }
  }
  readButton(now);
  readIrRemote();
  readSensors(now);
  checkGesture(now);
  if (pendingMqttMode >= 0) {
    currentMode = static_cast<uint8_t>(pendingMqttMode);
    displayEnabled = true;
    pendingMqttMode = -1;
    saveSettings();
  }
  if (pendingMqttBrightness >= 0) {
    currentBrightness = static_cast<uint8_t>(constrain(pendingMqttBrightness, 1, brightnessCap));
    displayEnabled = true;
    pendingMqttBrightness = -1;
    FastLED.setBrightness(currentBrightness);
    saveSettings();
  }
  if (pendingMqttDisplay >= 0) {
    setDisplayEnabled(pendingMqttDisplay != 0);
    pendingMqttDisplay = -1;
  }

  if (now - lastFrameAt >= FRAME_INTERVAL_MS) {
    lastFrameAt = now;
    ++frameCount;
    FastLED.clear();
    if (!displayEnabled) {
      FastLED.clear();
    } else if (tiltOverride) {
      updateGlitch(now);
    } else {
      updateEyes(now);
      if (customEyePixelsEnabled) {
        for (uint16_t pixel = 0; pixel < 128; ++pixel) {
          const uint32_t rgb = customEyePixels[pixel];
          leds[pixel] = CRGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
        }
      }
      // Render scrolling text on top of eye animations
      renderScrollText(now);
      updateMouth(now);
    }
    if (displayEnabled && batteryReady && batteryVoltage < BATTERY_LOW_WARNING_V && (now / 300) % 2 == 0) {
      for (uint8_t x = 0; x < 8; ++x) leds[MOUTH_START + x] = CRGB(255, 65, 0);
    }
    FastLED.show();
  }
  if (now - lastFrameCountAt >= 1000) {
    framesPerSecond = frameCount;
    frameCount = 0;
    lastFrameCountAt = now;
  }
  if (now - lastStatusBroadcastAt >= 200) {
    lastStatusBroadcastAt = now;
    String liveStatus = statusJson();
    webSocket.broadcastTXT(liveStatus);
  }
  updateStatusLed(now);
  if (sleepAt != 0 && static_cast<int32_t>(now - sleepAt) >= 0) {
    FastLED.clear(true);
    digitalWrite(STATUS_LED_PIN, LOW);
    esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(BUTTON_PIN), 0);
    esp_deep_sleep_start();
  }
  if (restartAt != 0 && static_cast<int32_t>(now - restartAt) >= 0) ESP.restart();
  esp_task_wdt_reset();
}
