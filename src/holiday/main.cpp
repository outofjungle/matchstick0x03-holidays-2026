#include <Arduino.h>
#include <FastLED.h>
#include "HomeSpan.h"
#include "common.h"
#include "lamp.h"
#include "pairing_config.h"
#include "triadic_rain.h"
#include "triadic_twinkle.h"

// Holiday 2026: triadic rain <-> triadic twinkle on a single 50-LED strand
// (DATA1 = GPIO9). STRAND_ORDER comes from platformio.ini.
//
// A shared primary hue drifts once around the color wheel every HUE_CYCLE_MS.
// After RAIN_LAPS laps of rain it crossfades to twinkle, which runs for
// TWINKLE_LAPS laps before crossfading back. Lap counts, HUE_CYCLE_MS (ms per
// lap) and FADE_MS (crossfade length) are set in platformio.ini.
// Pressing SW1 (GPIO46) crossfades to the other animation immediately and
// restarts the lap count. Holding SW1 for 10 s starts HomeSpan's WiFi setup AP.
//
// HomeKit: a plain on/off light (no dimming, no color). Off fades the strand to
// black and pauses the animation; On fades it back in where it left off.

#define PIN_CLK1 7
#define PIN_SW1  46
#define PIN_LED  42   // HomeSpan status LED

static constexpr uint32_t POWER_FADE_MS = 1000;    // fade time for HomeKit on/off
static constexpr uint32_t AP_HOLD_MS = 10000;      // SW1 hold to start the WiFi setup AP
static constexpr uint32_t TAP_MAX_MS = 2000;       // SW1 presses longer than this are not a "toggle"

#ifndef RAIN_LAPS
#define RAIN_LAPS 1
#endif
#ifndef TWINKLE_LAPS
#define TWINKLE_LAPS 1
#endif
static_assert(RAIN_LAPS >= 1 && TWINKLE_LAPS >= 1, "lap counts must be >= 1");

#ifndef HUE_CYCLE_MS
#define HUE_CYCLE_MS 60000                         // one lap of the wheel (1 min)
#endif
#ifndef FADE_MS
#define FADE_MS 30000                              // crossfade between animations (30 s)
#endif
static constexpr uint16_t HUE_STEP = (uint16_t)((65536UL * holiday::FRAME_MS) / HUE_CYCLE_MS);
static constexpr uint16_t FADE_FRAMES = FADE_MS / holiday::FRAME_MS;

enum Mode : uint8_t { RAIN, TWINKLE };
static const char* MODE_NAMES[] = { "rain", "twinkle" };

static CRGB leds[STRAND_LEDS];     // output
static CRGB bufA[STRAND_LEDS];     // outgoing animation during a fade
static CRGB bufB[STRAND_LEDS];     // incoming animation during a fade

static TriadicRain rain;
static TriadicTwinkle twinkle;
static DEV_Lamp* lamp = nullptr;
static uint8_t level = 255;        // 0-255 master fade for HomeKit on/off

static Mode mode = RAIN;           // current (or outgoing) animation
static bool fading = false;
static uint16_t fadeFrame = 0;
static uint16_t lapsInMode = 0;    // completed hue laps since the current animation started
static uint16_t huePhase = 0;      // top byte = primary hue; starts at 0 so lap 1 is a full lap

static void updateMode(Mode m, uint8_t hue) {
    if (m == RAIN) rain.update(hue); else twinkle.update(hue);
}
static void renderMode(Mode m, CRGB* out, uint8_t hue) {
    if (m == RAIN) rain.render(out, hue); else twinkle.render(out, hue);
}

static void startFade() {
    Mode next = (mode == RAIN) ? TWINKLE : RAIN;
    if (next == RAIN) rain.reset(); else twinkle.reset();
    fading = true;
    fadeFrame = 0;
    lapsInMode = 0;
    Serial.printf("%s -> %s\n", MODE_NAMES[mode], MODE_NAMES[next]);
}

static void frame() {
    // Ramp the master level toward the HomeKit power state.
    bool wantOn = lamp && lamp->isOn();
    constexpr uint8_t STEP = (uint8_t)(255 * holiday::FRAME_MS / POWER_FADE_MS);
    if (wantOn)  level = (level > 255 - STEP) ? 255 : level + STEP;
    else         level = (level < STEP) ? 0 : level - STEP;

    if (!wantOn && level == 0) {          // fully off: hold black, pause the animation
        fill_solid(leds, STRAND_LEDS, CRGB::Black);
        FastLED.show();
        return;
    }

    uint8_t hue = huePhase >> 8;
    Mode next = (mode == RAIN) ? TWINKLE : RAIN;

    updateMode(mode, hue);
    if (fading) updateMode(next, hue);

    if (!fading) {
        renderMode(mode, leds, hue);
    } else {
        renderMode(mode, bufA, hue);
        renderMode(next, bufB, hue);
        uint8_t mix = (uint8_t)((uint32_t)(fadeFrame + 1) * 255 / FADE_FRAMES);
        for (uint16_t i = 0; i < STRAND_LEDS; i++) leds[i] = blend(bufA[i], bufB[i], mix);

        if (++fadeFrame >= FADE_FRAMES) {
            fading = false;
            mode = next;
        }
    }
    if (level < 255) nscale8(leds, STRAND_LEDS, level);
    FastLED.show();

    // Advance the hue; a wrap means a full lap. Switch once the configured lap count is reached.
    uint16_t prev = huePhase;
    huePhase += HUE_STEP;
    if (huePhase < prev && !fading) {
        lapsInMode++;
        uint16_t lapsWanted = (mode == RAIN) ? RAIN_LAPS : TWINKLE_LAPS;
        Serial.printf("lap %u/%u of %s\n", lapsInMode, lapsWanted, MODE_NAMES[mode]);
        if (lapsInMode >= lapsWanted) startFade();
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);

    pinMode(PIN_CLK1, OUTPUT);   // unused by WS281x, driven HIGH per board convention
    digitalWrite(PIN_CLK1, HIGH);

    pinMode(PIN_SW1, INPUT_PULLUP);

    FastLED.addLeds<WS2811, STRAND_PIN, STRAND_ORDER>(leds, STRAND_LEDS);
    FastLED.setBrightness(STRAND_BRIGHTNESS);
    FastLED.clear(true);

    randomSeed(esp_random());
    rain.begin();
    twinkle.begin();
    Serial.println("=== Holiday 2026: triadic rain <-> twinkle ===");

    // HomeKit: one on/off light accessory
    homeSpan.setStatusPin(PIN_LED);
    homeSpan.setApSSID("Holiday-Setup");
    homeSpan.setApPassword("");                 // open network, as in the sputter project
    homeSpan.setPairingCode(PAIRING_SETUP_CODE);
    homeSpan.setQRID(PAIRING_SETUP_ID);
    homeSpan.begin(Category::Lighting, "Holiday Lights");

    new SpanAccessory();
        new Service::AccessoryInformation();
            new Characteristic::Identify();
            new Characteristic::Name("Holiday Lights");
            new Characteristic::Manufacturer("0x76656E Labs");
            new Characteristic::SerialNumber("HOL-2026");
            new Characteristic::Model("Matchstick 0x03");
            new Characteristic::FirmwareRevision("1.0.0");
        lamp = new DEV_Lamp();

    Serial.println("HomeKit ready. Press 'W' here to set WiFi, then pair with the Home app.");
}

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
    // Short press (on release): toggle animation. Ignored while off or mid-fade.
    if (lastBtn == LOW && btn == HIGH) {
        uint32_t held = now - pressMs;
        if (held >= 50 && held < TAP_MAX_MS && !fading && lamp && lamp->isOn()) startFade();
    }
    lastBtn = btn;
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
        frame();
    }
}
