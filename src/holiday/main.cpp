#include <Arduino.h>
#include <FastLED.h>
#include "HomeSpan.h"
#include "common.h"
#include "channel.h"
#include "pairing_config.h"

// Holiday 2026: two independent 50-LED strands, each running triadic rain <-> twinkle.
//   CH1: DATA1 = GPIO9   CH2: DATA2 = GPIO11   (STRAND_ORDER from platformio.ini)
//
// Each strand has its own HomeKit on/off lamp ("Holiday Lights 1" / "2") under one
// bridge. Off fades the strand to black and pauses it; On fades back in.
// See channel.h for the lap/crossfade settings.
//
// SW1 (GPIO46): tap = crossfade both strands (those that are on) to the other animation;
//               hold 10 s = start HomeSpan's WiFi setup AP.

#define PIN_CLK1 7
#define PIN_CLK2 8
#define PIN_SW1  46
#define PIN_LED  42   // HomeSpan status LED

static constexpr uint32_t AP_HOLD_MS = 10000;   // SW1 hold to start the WiFi setup AP
static constexpr uint32_t TAP_MAX_MS = 2000;    // SW1 presses longer than this are not a "toggle"

static constexpr int NUM_CHANNELS = 2;
static Channel channels[NUM_CHANNELS];

static void pollButton() {
    static bool lastBtn = HIGH;
    static uint32_t pressMs = 0;
    static bool apStarted = false;

    bool btn = digitalRead(PIN_SW1);
    uint32_t now = millis();

    if (lastBtn == HIGH && btn == LOW) {
        pressMs = now;
        apStarted = false;
    }
    // Long hold: start the WiFi setup AP once, while still held.
    if (btn == LOW && !apStarted && (now - pressMs) >= AP_HOLD_MS) {
        apStarted = true;
        Serial.println("SW1 held 10 s: starting WiFi setup AP");
        homeSpan.processSerialCommand("A");
    }
    // Short press (on release): switch animation on every strand that is on and not mid-fade.
    if (lastBtn == LOW && btn == HIGH) {
        uint32_t held = now - pressMs;
        if (held >= 50 && held < TAP_MAX_MS) {
            for (auto& c : channels)
                if (c.canToggle()) c.toggleAnimation();
        }
    }
    lastBtn = btn;
}

static void addLampAccessory(const char* name, const char* serial, Channel& channel, const char* logName) {
    new SpanAccessory();
        new Service::AccessoryInformation();
            new Characteristic::Identify();
            new Characteristic::Name(name);
            new Characteristic::Manufacturer("0x76656E Labs");
            new Characteristic::SerialNumber(serial);
            new Characteristic::Model("Matchstick 0x03");
            new Characteristic::FirmwareRevision("1.1.0");
        channel.begin(logName, new DEV_Lamp());
}

void setup() {
    Serial.begin(115200);
    delay(500);

    // CLK pins unused by WS281x, driven HIGH per board convention
    pinMode(PIN_CLK1, OUTPUT);
    pinMode(PIN_CLK2, OUTPUT);
    digitalWrite(PIN_CLK1, HIGH);
    digitalWrite(PIN_CLK2, HIGH);
    pinMode(PIN_SW1, INPUT_PULLUP);

    FastLED.addLeds<WS2811, STRAND_PIN,  STRAND_ORDER>(channels[0].leds, STRAND_LEDS);
    FastLED.addLeds<WS2811, STRAND_PIN2, STRAND_ORDER>(channels[1].leds, STRAND_LEDS);
    FastLED.setBrightness(STRAND_BRIGHTNESS);
    FastLED.clear(true);

    randomSeed(esp_random());
    Serial.println("=== Holiday 2026: 2x triadic rain <-> twinkle ===");

    // HomeKit: a bridge with two on/off light accessories
    homeSpan.setStatusPin(PIN_LED);
    homeSpan.setApSSID("Holiday-Setup");
    homeSpan.setApPassword("");                 // open network, as in the sputter project
    homeSpan.setPairingCode(PAIRING_SETUP_CODE);
    homeSpan.setQRID(PAIRING_SETUP_ID);
    homeSpan.begin(Category::Bridges, "Holiday Lights");

    new SpanAccessory();   // bridge accessory (required first)
        new Service::AccessoryInformation();
            new Characteristic::Identify();
            new Characteristic::Name("Holiday Lights");
            new Characteristic::Manufacturer("0x76656E Labs");
            new Characteristic::SerialNumber("HOL-2026");
            new Characteristic::Model("Matchstick 0x03");
            new Characteristic::FirmwareRevision("1.1.0");

    addLampAccessory("Holiday Lights 1", "HOL-2026-1", channels[0], "CH1");
    addLampAccessory("Holiday Lights 2", "HOL-2026-2", channels[1], "CH2");

    Serial.println("HomeKit ready. Press 'W' here to set WiFi, then pair with the Home app.");
}

void loop() {
    homeSpan.poll();
    pollButton();

    static uint32_t lastMs = millis();
    static uint32_t acc = 0;
    uint32_t now = millis();
    acc += now - lastMs;
    lastMs = now;

    if (acc >= holiday::FRAME_MS) {
        acc = (acc > 2 * holiday::FRAME_MS) ? 0 : acc - holiday::FRAME_MS;   // no burst catch-up after a stall
        for (auto& c : channels) c.frame();
        FastLED.show();
    }
}
