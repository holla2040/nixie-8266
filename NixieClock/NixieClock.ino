/*
 * IN-14 Nixie Clock - ESP8266 (Wemos D1 mini) NTP conversion
 * Replaces the PIC16F630/676 on the tubeclock.com 6-tube IN-14 kit.
 * Drives two daisy-chained Supertex HV5622 shift-register drivers.
 *
 * Levels: ESP drives 3.3V into the 5V HV5622 logic (VIH = VDD-2 ~= 3.0-3.1V).
 * Thin but usually-OK margin, so drive CLK/DATA/LE/BL direct; add a 74HCT125
 * buffer (Vcc = board 5V) only if digits glitch.
 *
 * Build (see PLAN.html section 9):
 *   arduino-cli compile --fqbn esp8266:esp8266:d1_mini ./NixieClock
 *   arduino-cli upload -p /dev/ttyUSB0 --fqbn esp8266:esp8266:d1_mini ./NixieClock
 */

#include <ESP8266WiFi.h>
#include <ArduinoOTA.h>   // over-the-air firmware updates (pulls in ESP8266mDNS)
#include <time.h>

// ---------------- user config ----------------
const char* WIFI_SSID = "your-ssid";
const char* WIFI_PASS = "your-password";

// POSIX TZ string (DST handled automatically). Examples:
//   US Eastern : "EST5EDT,M3.2.0,M11.1.0"
//   US Pacific : "PST8PDT,M3.2.0,M11.1.0"
//   UK         : "GMT0BST,M3.5.0/1,M10.5.0"
//   Central EU : "CET-1CEST,M3.5.0,M10.5.0/3"
const char* MY_TZ = "EST5EDT,M3.2.0,M11.1.0";

const bool HOUR_12     = true;   // true = 12-hour, false = 24-hour
const bool BLANK_LEAD0 = true;   // blank a leading zero on the hour

// OTA (over-the-air firmware update over WiFi). Reach the board at
// <OTA_HOSTNAME>.local once it is on the network. Set OTA_PASSWORD to ""
// to disable auth (not recommended).
const char* OTA_HOSTNAME = "nixie-clock";
const char* OTA_PASSWORD = "nixie-ota";

// Set to 1 to run channel-discovery mode (see PLAN section 6).
#define WALK_A_BIT 0

// ---------------- pin map (Wemos D1 mini) ----------------
const uint8_t PIN_DATA = D7;   // GPIO13 -> HV5622 DATA_IN (U1)    [direct; opt 74HCT125]
const uint8_t PIN_CLK  = D5;   // GPIO14 -> HV5622 CLOCK   (shared) [direct; opt 74HCT125]
const uint8_t PIN_LE   = D6;   // GPIO12 -> HV5622 /LE     (shared) [direct; opt 74HCT125]
const uint8_t PIN_BL   = D1;   // GPIO5  -> HV5622 /BL     (shared, optional)
// POL: tie HV5622 /POL high (5V) in hardware for non-inverted output.

const uint8_t BLANK = 0xFF;    // sentinel "this tube off"

// ---------------- digit -> bit map ----------------
// bitMap[tube][digit] = position (0..63) of that cathode in the 64-bit
// shift stream (bit 0 is shifted FIRST). FILL FROM WALK-A-BIT / CONTINUITY.
// Tubes left->right: 0=HourHi 1=HourLo 2=MinHi 3=MinLo 4=SecHi 5=SecLo
// Digit index 0..9 = the displayed numeral.
int bitMap[6][10] = {
  /* HourHi */ { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1 },
  /* HourLo */ { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1 },
  /* MinHi  */ { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1 },
  /* MinLo  */ { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1 },
  /* SecHi  */ { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1 },
  /* SecLo  */ { -1,-1,-1,-1,-1,-1,-1,-1,-1,-1 },
};

// ---------------- low-level shift ----------------
// HV5622 captures DATA on the HIGH->LOW edge of CLOCK; LE high transfers
// the shift register into the output latches.
void shift64(uint64_t v) {
  digitalWrite(PIN_LE, LOW);
  for (int i = 0; i < 64; i++) {
    digitalWrite(PIN_DATA, (uint8_t)((v >> i) & 1ULL));
    digitalWrite(PIN_CLK, HIGH);
    digitalWrite(PIN_CLK, LOW);          // data captured on this falling edge
  }
  digitalWrite(PIN_LE, HIGH);            // latch shift register -> outputs
  digitalWrite(PIN_LE, LOW);
}

void showDigits(const uint8_t d[6]) {
  uint64_t frame = 0;
  for (int t = 0; t < 6; t++) {
    if (d[t] <= 9) {
      int b = bitMap[t][d[t]];
      if (b >= 0) frame |= (1ULL << b);
    }
  }
  shift64(frame);
}

// ---------------- setup ----------------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_DATA, OUTPUT);
  pinMode(PIN_CLK,  OUTPUT);
  pinMode(PIN_LE,   OUTPUT);
  pinMode(PIN_BL,   OUTPUT);
  digitalWrite(PIN_CLK, LOW);
  digitalWrite(PIN_LE,  LOW);
  digitalWrite(PIN_BL,  HIGH);           // /BL high = display on (full brightness)
  shift64(0);                            // blank all tubes

#if WALK_A_BIT == 0
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(250); Serial.print('.'); }
  Serial.println(" connected");
  configTime(MY_TZ, "pool.ntp.org", "time.nist.gov");
  Serial.print("Waiting for NTP");
  while (time(nullptr) < 100000) { delay(250); Serial.print('.'); }
  Serial.println(" synced");

  // ---- OTA setup ----
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  if (OTA_PASSWORD[0] != '\0') ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { shift64(0); Serial.println("OTA: start"); });
  ArduinoOTA.onEnd([]()   { Serial.println("\nOTA: done"); });
  ArduinoOTA.onProgress([](unsigned int p, unsigned int t) {
    Serial.printf("OTA: %u%%\r", (p * 100) / t);
  });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("OTA: error %u\n", e); });
  ArduinoOTA.begin();
  Serial.printf("OTA ready: %s.local (%s)\n",
                OTA_HOSTNAME, WiFi.localIP().toString().c_str());
#endif
}

// ---------------- loop ----------------
#if WALK_A_BIT
// Discovery mode: lights one channel per second and prints its number.
// Record which (tube,digit) lights for each channel, then fill bitMap[][].
void loop() {
  static int n = 0;
  Serial.printf("channel %d\n", n);
  shift64(1ULL << n);
  n = (n + 1) & 63;
  delay(1000);
}
#else
void loop() {
  ArduinoOTA.handle();          // service OTA update requests

  time_t now = time(nullptr);
  struct tm tmv;
  localtime_r(&now, &tmv);

  int h = tmv.tm_hour;
  if (HOUR_12) { h %= 12; if (h == 0) h = 12; }

  uint8_t d[6] = {
    (uint8_t)(h / 10),            (uint8_t)(h % 10),
    (uint8_t)(tmv.tm_min / 10),   (uint8_t)(tmv.tm_min % 10),
    (uint8_t)(tmv.tm_sec / 10),   (uint8_t)(tmv.tm_sec % 10),
  };
  if (BLANK_LEAD0 && d[0] == 0) d[0] = BLANK;

  showDigits(d);
  delay(200);
}
#endif
