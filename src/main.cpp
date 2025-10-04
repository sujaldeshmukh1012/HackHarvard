#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <TinyGPSPlus.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <BluetoothSerial.h>   // NEW

// ================== USER CONFIG ==================
static const char* USER_ID = "USER_001";            
uint8_t MASTER_MAC[6] = {0x24,0x6F,0x28,0xAA,0xBB,0xCC};
// Pins
#define PIN_GPS_RX   16
#define PIN_GPS_TX   17
#define PIN_LED_BLUE 26
#define PIN_LED_RED  27
#define PIN_BUTTON   14
#define PIN_BUZZER   25
// OLED
#define OLED_WIDTH   128
#define OLED_HEIGHT  32
#define OLED_ADDR    0x3C
#define OLED_RESET   -1
// Button timing (ms)
#define DEBOUNCE_MS      35
#define MULTICLICK_GAP   450
#define LONGPRESS_MS     3000
// Send period
#define SEND_PERIOD_MS   1000
// Bluetooth
#define BT_DEVICE_NAME   "ESP32-GPS-Node"
#define BT_TIMEOUT_MS    (3 * 60 * 1000)
// ================== END USER CONFIG ==============

// GPS
HardwareSerial GPS(1);
TinyGPSPlus gps;

// OLED
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);

// Bluetooth
BluetoothSerial SerialBT;
bool btActive = false;
unsigned long btActivatedAt = 0;

// State
String modeText = "Mode: Safe mode";
String lastEventText = "";
unsigned long eventTextUntil = 0;

// Button handling
enum ButtonEvent { BTN_NONE, BTN_SINGLE, BTN_LONG, BTN_TRIPLE };
struct ButtonState {
  bool lastLevel = HIGH;
  unsigned long lastChange = 0;
  unsigned long pressStart = 0;
  int clickCount = 0;
  bool longReported = false;
} btn;

// LEDs + buzzer helpers
void setBlue(bool on){ digitalWrite(PIN_LED_BLUE, on); }
void setRed(bool on){ digitalWrite(PIN_LED_RED, on); }
void buzz(uint16_t ms){
  digitalWrite(PIN_BUZZER, HIGH);
  delay(ms);
  digitalWrite(PIN_BUZZER, LOW);
}

// ESP-NOW payload
#pragma pack(push,1)
struct Payload {
  char userId[24];
  uint8_t mac[6];
  double latitude;
  double longitude;
  bool validFix;
  uint8_t sats;
  float hdop;
  uint32_t unixTime;
} ;
#pragma pack(pop)

// Peer status
esp_now_peer_info_t peerInfo = {};
volatile bool espnowReady = false;

void onEspNowSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  (void)mac_addr; (void)status;
}

// Bluetooth control
void startBluetooth() {
  if (!btActive) {
    SerialBT.begin(BT_DEVICE_NAME);
    btActive = true;
    btActivatedAt = millis();
    lastEventText = "BT: ON";
    eventTextUntil = millis() + 2000;
  }
}

void stopBluetooth() {
  if (btActive) {
    SerialBT.end();
    btActive = false;
    lastEventText = "BT: OFF";
    eventTextUntil = millis() + 2000;
  }
}

// Initialize ESP-NOW
void initEspNow() {
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    setRed(true);
    while(true){ delay(1000); }
  }
  esp_now_register_send_cb(onEspNowSent);

  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, MASTER_MAC, 6);
  peerInfo.channel = 0;     
  peerInfo.encrypt = false; 
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    setRed(true);
    while(true){ delay(1000); }
  }
  espnowReady = true;
}

// Compose/send
void sendNow() {
  if (!espnowReady) return;

  Payload p{};
  strlcpy(p.userId, USER_ID, sizeof(p.userId));

  uint8_t mac[6];
  WiFi.macAddress(mac);
  memcpy(p.mac, mac, 6);

  p.validFix  = gps.location.isValid() && gps.location.isUpdated();
  p.latitude  = gps.location.isValid() ? gps.location.lat() : 0.0;
  p.longitude = gps.location.isValid() ? gps.location.lng() : 0.0;
  p.sats      = gps.satellites.isValid() ? (uint8_t)gps.satellites.value() : 0;
  p.hdop      = gps.hdop.isValid() ? gps.hdop.hdop() : 99.9f;
  p.unixTime  = millis()/1000; // keep simple
  esp_now_send(MASTER_MAC, (uint8_t*)&p, sizeof(p));
}

// Draw UI
void drawScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0,0);
  if (btActive) {
    display.printf("Connect to %s", BT_DEVICE_NAME);
  } else if (millis() < eventTextUntil && lastEventText.length()) {
    display.print(lastEventText);
  } else {
    display.print(modeText);
  }

  if (!btActive) {
    display.setCursor(0,12);
    if (gps.location.isValid()) display.printf("Lat: %.5f", gps.location.lat());
    else display.print("Lat: ---");
    display.setCursor(0,22);
    if (gps.location.isValid()) display.printf("Lon: %.5f", gps.location.lng());
    else display.print("Lon: ---");
  }

  display.display();
}

// Report event
void reportEvent(ButtonEvent ev) {
  switch(ev) {
    case BTN_SINGLE:
      lastEventText = "Button: Single";
      setBlue(true); buzz(60); setBlue(false);
      break;
    case BTN_LONG:
      lastEventText = "Button: Long";
      setRed(true); buzz(200); setRed(false);
      break;
    case BTN_TRIPLE:
      // Toggle Bluetooth mode
      if (btActive) stopBluetooth();
      else startBluetooth();
      break;
    default: return;
  }
  eventTextUntil = millis() + 2000;
}

// Button FSM (unchanged)
ButtonEvent pollButton() {
  ButtonEvent ret = BTN_NONE;
  bool level = digitalRead(PIN_BUTTON);
  if (level != btn.lastLevel && (millis() - btn.lastChange) > DEBOUNCE_MS) {
    btn.lastLevel = level;
    btn.lastChange = millis();
    if (level == LOW) {
      btn.pressStart = millis();
      btn.longReported = false;
    } else {
      unsigned long pressDur = millis() - btn.pressStart;
      if (pressDur >= LONGPRESS_MS) { btn.clickCount=0; ret=BTN_LONG; }
      else btn.clickCount++;
    }
  }
  if (btn.lastLevel == LOW && !btn.longReported) {
    if ((millis() - btn.pressStart) >= LONGPRESS_MS) {
      btn.longReported=true; btn.clickCount=0; ret=BTN_LONG;
    }
  }
  static unsigned long lastReleaseTime = 0;
  if (btn.lastLevel==HIGH && btn.clickCount>0) {
    if (lastReleaseTime==0) lastReleaseTime=btn.lastChange;
    if ((millis()-lastReleaseTime) > MULTICLICK_GAP) {
      if (btn.clickCount>=3) ret=BTN_TRIPLE;
      else if (btn.clickCount==1) ret=BTN_SINGLE;
      btn.clickCount=0; lastReleaseTime=0;
    }
  } else if (btn.lastLevel==LOW) lastReleaseTime=0;
  return ret;
}

void pumpGPS(){ while (GPS.available()) gps.encode(GPS.read()); }

// ================== SETUP/LOOP ==================
unsigned long lastSend = 0;

void setup() {
  pinMode(PIN_LED_BLUE, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  GPS.begin(9600, SERIAL_8N1, PIN_GPS_RX, PIN_GPS_TX);

  Wire.begin();
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    setRed(true); while(true){ delay(1000); }
  }
  display.clearDisplay(); display.display();
  initEspNow();
}

void loop() {
  ButtonEvent ev = pollButton();
  if (ev != BTN_NONE) reportEvent(ev);

  if (btActive) {
    if (millis() - btActivatedAt > BT_TIMEOUT_MS) stopBluetooth();
  } else {
    pumpGPS();
    if (millis() - lastSend >= SEND_PERIOD_MS) {
      lastSend = millis();
      sendNow();
    }
  }
  drawScreen();
}
