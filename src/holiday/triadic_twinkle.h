#pragma once

#include "common.h"

// Triadic twinkle for a single strand, ported from homekit-matchstick-sputter
// (animation/twinkle/twinkle_base.h + triadic_twinkle.h).
//
// Base layer: MarkovBase around the primary hue.
// Twinkle layer: slots, each running a 4-phase cycle on one LED:
//   1. Crash down  - rapid fade to black
//   2. Rise up     - rapid rise to full brightness in a triadic hue
//   3. Sat journey - slow saturation shift toward the far end (color <-> white)
//   4. Final crash - rapid fade to black, LED rejoins the base layer

class TriadicTwinkle {
public:
    static constexpr uint8_t  MAX_TWINKLES = 10;     // original: 20 per 200 LEDs (10%); doubled for 50 LEDs
    static constexpr uint8_t  CRASH_FRAMES = 2;
    static constexpr uint8_t  RISE_FRAMES = 2;
    static constexpr uint8_t  FINAL_CRASH_FRAMES = 2;
    static constexpr uint8_t  BRIGHTNESS_STEP = 128;
    static constexpr uint8_t  SAT_STEP = 30;
    static constexpr uint8_t  SAT_FLOOR = 170;       // twinkles fade from 255 down to this, never to white (0 = original behavior)
    static constexpr uint8_t  MAX_SPAWN_ATTEMPTS = 10;
    static constexpr uint8_t  SPAWNS_PER_FRAME = 3;
    static constexpr uint16_t RAMP_FRAMES = 4000 / holiday::FRAME_MS;  // density ramps up over ~4 s

    void begin() { reset(); }

    void reset() {
        base.reset();
        for (auto& t : slots) t.phase = NONE;
        rampFrame = 0;
    }

    void update(uint8_t primary) {
        base.update();
        updateTwinkles(primary);
    }

    void render(CRGB* leds, uint8_t primary) const {
        using namespace holiday;
        for (uint16_t i = 0; i < N; i++) leds[i] = base.color(i, primary);
        for (auto& t : slots)
            if (t.phase != NONE) leds[t.led] = CHSV(t.hue, t.sat, t.brightness);
    }

private:
    enum Phase : uint8_t { NONE, CRASH_DOWN, RISE_UP, SAT_JOURNEY, FINAL_CRASH };

    struct Slot {
        uint16_t led;
        Phase phase;
        uint8_t hue, sat, targetSat, brightness;
        int8_t satDir;
        uint8_t frame, crashLimit, riseLimit, finalLimit;
    };

    holiday::MarkovBase base;
    Slot slots[MAX_TWINKLES] = {};
    uint16_t rampFrame = 0;

    void updateTwinkles(uint8_t primary) {
        for (auto& t : slots) {
            if (t.phase == NONE) continue;
            t.frame++;

            switch (t.phase) {
            case CRASH_DOWN:
                t.brightness = t.brightness >= BRIGHTNESS_STEP ? t.brightness - BRIGHTNESS_STEP : 0;
                if (t.frame >= t.crashLimit || t.brightness == 0) {
                    t.phase = RISE_UP;
                    t.frame = 0;
                    t.brightness = 0;
                    holiday::pickTriadicColor(primary, t.hue, t.sat);
                    // Stay in the same three colors: drift from the picked saturation toward SAT_FLOOR
                    // (or up to 255 if it started below the floor)
                    t.targetSat = SAT_FLOOR;
                    t.satDir = t.sat >= SAT_FLOOR ? -1 : 1;
                }
                break;

            case RISE_UP:
                t.brightness = (int)t.brightness + BRIGHTNESS_STEP <= 255 ? t.brightness + BRIGHTNESS_STEP : 255;
                if (t.frame >= t.riseLimit || t.brightness == 255) {
                    t.phase = SAT_JOURNEY;
                    t.frame = 0;
                    t.brightness = 255;
                }
                break;

            case SAT_JOURNEY:
                if (t.satDir > 0) t.sat = t.sat + SAT_STEP <= 255 ? t.sat + SAT_STEP : 255;
                else              t.sat = t.sat >= SAT_STEP ? t.sat - SAT_STEP : 0;
                if ((t.satDir > 0 && t.sat >= t.targetSat) || (t.satDir < 0 && t.sat <= t.targetSat)) {
                    t.phase = FINAL_CRASH;
                    t.frame = 0;
                }
                break;

            case FINAL_CRASH:
                t.brightness = t.brightness >= BRIGHTNESS_STEP ? t.brightness - BRIGHTNESS_STEP : 0;
                if (t.frame >= t.finalLimit || t.brightness == 0) t.phase = NONE;
                break;

            default: break;
            }
        }

        if (rampFrame < RAMP_FRAMES) rampFrame++;
        spawn();
    }

    bool ledBusy(uint16_t led) const {
        for (auto& t : slots)
            if (t.phase != NONE && t.led == led) return true;
        return false;
    }

    void spawn() {
        int active = 0;
        for (auto& t : slots) if (t.phase != NONE) active++;

        int target = (int)((long)MAX_TWINKLES * rampFrame / RAMP_FRAMES);
        int toSpawn = min(target - active, (int)SPAWNS_PER_FRAME);

        for (int s = 0; s < toSpawn; s++) {
            bool spawned = false;
            for (int a = 0; a < MAX_SPAWN_ATTEMPTS && !spawned; a++) {
                uint16_t led = random(holiday::N);
                if (ledBusy(led)) continue;
                for (auto& t : slots) {
                    if (t.phase != NONE) continue;
                    t.led = led;
                    t.phase = CRASH_DOWN;
                    t.frame = 0;
                    t.brightness = base.brightness(led);
                    t.crashLimit = CRASH_FRAMES + random(3) - 1;
                    t.riseLimit  = RISE_FRAMES + random(3) - 1;
                    t.finalLimit = FINAL_CRASH_FRAMES + random(3) - 1;
                    spawned = true;
                    break;
                }
                break;   // found a free LED; if no free slot, give up
            }
            if (!spawned) break;
        }
    }
};
