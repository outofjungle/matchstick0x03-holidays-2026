#pragma once

#include <Arduino.h>
#include <FastLED.h>

// Shared constants and the Markov base layer used by every holiday animation.
// Hues use FastLED's 8-bit scale (0-255 = full circle); 120deg == 85.

namespace holiday {

constexpr uint16_t N = STRAND_LEDS;
constexpr uint32_t FRAME_MS = 50;           // 20 fps

constexpr uint8_t TRIAD[3] = {0, 85, 170};  // 0, 120, 240 degrees
constexpr uint8_t HUE_JITTER = 3;           // +/- hue units on each overlay color
constexpr uint8_t PRIMARY_SAT = 255;        // original sputter used 0 (white) for the primary hue

// Pick one of the three triadic hues around `primary`, with a little jitter.
inline void pickTriadicColor(uint8_t primary, uint8_t& hue, uint8_t& sat) {
    int idx = random(3);
    int jitter = random(-(int)HUE_JITTER, HUE_JITTER + 1);
    hue = (uint8_t)(primary + TRIAD[idx] + jitter);
    sat = (idx == 0) ? PRIMARY_SAT : 255;
}

// Per-LED random-walk base layer: hue, brightness and saturation each drift
// with momentum around the primary hue (ported from markov_base_layer.h).
class MarkovBase {
public:
    static constexpr int8_t  HUE_SPREAD = 4;      // +/- hue units (~ +/-5 deg)
    static constexpr uint8_t BASE_BRIGHTNESS = 40;
    static constexpr uint8_t MAX_BRIGHTNESS = 220;
    static constexpr uint8_t MIN_SATURATION = 128;
    static constexpr uint8_t KNOCK_ZERO_PCT = 5;

    void reset() {
        for (uint16_t i = 0; i < N; i++) {
            hueOff[i] = random(-HUE_SPREAD, HUE_SPREAD + 1);
            hueDir[i] = random(3) - 1;
            bright[i] = random(BASE_BRIGHTNESS, MAX_BRIGHTNESS + 1);
            brightDir[i] = random(3) - 1;
            float u = random(1000) / 1000.0f;
            sat[i] = constrain((int)((1.0f - powf(u, 4.0f)) * 255), MIN_SATURATION, 255);
            satDir[i] = random(3) - 1;
        }
    }

    CRGB color(uint16_t i, uint8_t primary) const {
        return CHSV((uint8_t)(primary + hueOff[i]), sat[i], bright[i]);
    }

    uint8_t brightness(uint16_t i) const { return bright[i]; }

    void update() {
        for (uint16_t i = 0; i < N; i++) {
            // Hue
            int8_t d = markov(hueDir[i]);
            if (hueOff[i] >= HUE_SPREAD && d > 0) d = markov(-1);
            else if (hueOff[i] <= -HUE_SPREAD && d < 0) d = markov(1);
            hueDir[i] = d;
            hueOff[i] = constrain(hueOff[i] + d, -HUE_SPREAD, HUE_SPREAD);

            // Brightness
            int8_t b = markovBright(brightDir[i]);
            if (bright[i] >= MAX_BRIGHTNESS && b > 0) {
                if (random(100) < KNOCK_ZERO_PCT) {
                    bright[i] = 0; brightDir[i] = 0;
                    continue;
                }
                b = markovBright(-1);
            } else if (bright[i] <= BASE_BRIGHTNESS && b < 0) {
                b = markovBright(1);
            }
            brightDir[i] = b;
            bright[i] = constrain((int)bright[i] + b * 2, BASE_BRIGHTNESS, MAX_BRIGHTNESS);

            // Saturation
            int8_t s = markovSat(satDir[i], sat[i]);
            if (sat[i] >= 255 && s > 0) s = markovSat(-1, 255);
            else if (sat[i] <= MIN_SATURATION && s < 0) s = markovSat(1, MIN_SATURATION);
            satDir[i] = s;
            sat[i] = constrain((int)sat[i] + s * 2, MIN_SATURATION, 255);
        }
    }

private:
    int8_t  hueOff[N], hueDir[N], brightDir[N], satDir[N];
    uint8_t bright[N], sat[N];

    static int8_t markov(int8_t dir) {
        int roll = random(100);
        if (dir == 0) return roll < 33 ? -1 : (roll < 67 ? 0 : 1);
        if (roll < 60) return dir;
        if (roll < 80) return 0;
        return -dir;
    }

    static int8_t markovBright(int8_t dir) {
        int roll = random(100);
        if (dir == 0) return roll < 60 ? 1 : (roll < 80 ? 0 : -1);
        if (dir > 0)  return roll < 70 ? 1 : (roll < 85 ? 0 : -1);
        return roll < 40 ? -1 : (roll < 70 ? 0 : 1);
    }

    // Simplified from the original's bias table: gentle pull toward high saturation.
    static int8_t markovSat(int8_t dir, uint8_t s) {
        int bias = (s - MIN_SATURATION) / 8;   // 0..15
        int roll = random(100);
        if (dir == 0) return roll < 40 + bias ? 1 : (roll < 70 ? 0 : -1);
        if (dir > 0)  return roll < 60 + bias / 2 ? 1 : (roll < 85 ? 0 : -1);
        return roll < 60 - bias / 2 ? -1 : (roll < 85 ? 0 : 1);
    }
};

}  // namespace holiday
