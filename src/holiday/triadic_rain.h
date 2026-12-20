#pragma once

#include "common.h"

// Triadic rain for a single strand, ported from homekit-matchstick-sputter
// (animation/rain/rain_base.h + triadic_rain.h).
//
// Base layer: MarkovBase around the primary hue.
// Raindrop layer: stationary drops fade in/out with a time-varying Gaussian.
//   Each drop picks one of three triadic hues (primary, +120deg, +240deg).
// The primary hue is supplied by the caller each frame (it drifts around the wheel).

class TriadicRain {
public:
    static constexpr uint8_t RAINDROP_LENGTH = 11;          // must be odd
    static constexpr uint8_t RAINDROP_MAX_FRAMES = 30;      // 1.5 s lifecycle
    static constexpr float   MIN_VARIANCE = 0.1f;
    static constexpr float   MAX_VARIANCE = 10.0f;
    static constexpr uint8_t MAX_RAINDROPS = 3;             // original: 6 per 200 LEDs
    static constexpr uint8_t MAX_SPAWN_ATTEMPTS = 10;

    void begin() { reset(); }

    void reset() {
        base.reset();
        for (auto& d : drops) d.active = false;
        framesSinceSpawn = 0;
    }

    // Advance one frame.
    void update(uint8_t primary) {
        base.update();
        updateDrops(primary);
    }

    void render(CRGB* leds, uint8_t primary) const {
        using namespace holiday;
        for (uint16_t i = 0; i < N; i++) {
            CRGB baseColor = base.color(i, primary);
            CRGB out = baseColor;
            uint8_t best = 0;
            for (auto& d : drops) {
                if (!d.active) continue;
                int16_t half = RAINDROP_LENGTH / 2;
                if (i < d.center - half || i > d.center + half) continue;
                uint8_t w = blendFactor(d, i);
                if (w > best) {
                    best = w;
                    out = blend(baseColor, CHSV(d.hue, d.sat, 255), w);
                }
            }
            leds[i] = out;
        }
    }

private:
    struct Raindrop {
        int16_t center;
        uint8_t frame;
        uint8_t hue, sat;
        bool active;
    };

    holiday::MarkovBase base;
    Raindrop drops[MAX_RAINDROPS] = {};
    uint32_t framesSinceSpawn = 0;

    bool collides(int16_t pos) const {
        for (auto& d : drops)
            if (d.active && abs(pos - d.center) < RAINDROP_LENGTH) return true;
        return false;
    }

    void updateDrops(uint8_t primary) {
        using namespace holiday;
        int active = 0;
        for (auto& d : drops) {
            if (!d.active) continue;
            if (++d.frame >= RAINDROP_MAX_FRAMES) d.active = false;
            else active++;
        }

        framesSinceSpawn++;
        if (active >= MAX_RAINDROPS) return;

        int interval = (N + RAINDROP_LENGTH) / MAX_RAINDROPS;
        int chance = min<int>((framesSinceSpawn * 100) / interval, 100);
        if (random(100) >= chance) return;

        for (int a = 0; a < MAX_SPAWN_ATTEMPTS; a++) {
            int16_t pos = random(0, N);
            if (collides(pos)) continue;
            for (auto& d : drops) {
                if (d.active) continue;
                d.center = pos;
                d.frame = 0;
                pickTriadicColor(primary, d.hue, d.sat);
                d.active = true;
                framesSinceSpawn = 0;
                return;
            }
            return;
        }
    }

    static uint8_t blendFactor(const Raindrop& d, int16_t pos) {
        float x = (float)(pos - d.center);
        float progress = d.frame / (float)RAINDROP_MAX_FRAMES;
        float variance = MIN_VARIANCE + progress * (MAX_VARIANCE - MIN_VARIANCE);
        float f = expf(-(x * x) / (2.0f * variance)) * (1.0f - progress);
        return (uint8_t)constrain((int)(f * 255.0f + 0.5f), 0, 255);
    }
};
