#pragma once

#include "HomeSpan.h"

// HomeKit LightBulb with a single On characteristic: plain on/off, no dimming, no color.
// The animation code reads isOn() each frame; HomeKit writes arrive via update().
struct DEV_Lamp : Service::LightBulb {
    SpanCharacteristic* power;
    bool on = true;   // lamp powers up ON

    DEV_Lamp() : Service::LightBulb() {
        power = new Characteristic::On(true);
    }

    boolean update() override {
        on = power->getNewVal();
        Serial.printf("HomeKit: lamp %s\n", on ? "ON" : "OFF");
        return true;
    }

    bool isOn() const { return on; }
};
