#include <Arduino.h>
#include <FastLED.h>

// Step 1: identify the strand's color order.
//
// Firmware sends pure RED, then GREEN, then BLUE to every LED, assuming the
// strand is wired RGB. Press SW1 (GPIO46) or send any key over serial to advance.
//
// Write down the color you actually SEE for each step, then look up the order:
//
//   RED step | GREEN step | BLUE step  =>  STRAND_ORDER
//   ---------+------------+-----------+------------
//   red      | green      | blue       =>  RGB
//   green    | red        | blue       =>  GRB
//   blue     | green      | red        =>  BGR
//   red      | blue       | green      =>  RBG
//   green    | blue       | red        =>  GBR
//   blue     | red        | green      =>  BRG

#define PIN_CLK1  7
#define PIN_SW1   46

static CRGB leds[STRAND_LEDS];

struct Step { CRGB color; const char* name; };
static const Step STEPS[] = {
    { CRGB::Red,   "RED"   },
    { CRGB::Green, "GREEN" },
    { CRGB::Blue,  "BLUE"  },
};
static const int NUM_STEPS = sizeof(STEPS) / sizeof(STEPS[0]);
static int stepIdx = 0;

static void apply() {
    fill_solid(leds, STRAND_LEDS, STEPS[stepIdx].color);
    FastLED.show();
    Serial.printf("Step %d/%d: sent %s to all %d LEDs. What color do you see?\n",
                  stepIdx + 1, NUM_STEPS, STEPS[stepIdx].name, STRAND_LEDS);
}

void setup() {
    Serial.begin(115200);
    delay(500);

    pinMode(PIN_CLK1, OUTPUT);   // unused by WS281x, driven HIGH per board convention
    digitalWrite(PIN_CLK1, HIGH);
    pinMode(PIN_SW1, INPUT_PULLUP);

    FastLED.addLeds<WS2811, STRAND_PIN, RGB>(leds, STRAND_LEDS);
    FastLED.setBrightness(STRAND_BRIGHTNESS);

    Serial.println("=== Color order test (sending as RGB) ===");
    Serial.println("Press SW1 or any serial key to advance RED -> GREEN -> BLUE.");
    Serial.println("seen R,G,B: rgb=RGB  grb=GRB  bgr=BGR  rbg=RBG  gbr=GBR  brg=BRG");
    apply();
}

void loop() {
    static bool lastBtn = HIGH;
    static uint32_t pressMs = 0;

    bool btn = digitalRead(PIN_SW1);
    if (lastBtn == HIGH && btn == LOW) pressMs = millis();

    bool advance = false;
    if (lastBtn == LOW && btn == HIGH && (millis() - pressMs) >= 50) advance = true;
    if (Serial.available()) {
        while (Serial.available()) Serial.read();
        advance = true;
    }
    lastBtn = btn;

    if (advance) {
        stepIdx = (stepIdx + 1) % NUM_STEPS;
        apply();
    }
}
