# Matchstick 0x03: Holidays 2026

Two independent 50-LED strands on DATA1 (GPIO9) and DATA2 (GPIO11), same controller as `matchstick0x03-test`.
Step 1 tests CH1 only; CH2 is assumed to have the same color order.

## Step 1: find the color order

    make flash-colortest

All LEDs show RED, then GREEN, then BLUE (SW1 or any serial key advances).
The firmware sends them as RGB, so what you see tells you the real order:

| RED shows | GREEN shows | BLUE shows | Order |
|-----------|-------------|------------|-------|
| red       | green       | blue       | RGB   |
| green     | red         | blue       | GRB   |
| blue      | green       | red        | BGR   |
| red       | blue        | green      | RBG   |
| green     | blue        | red        | GBR   |
| blue      | red         | green      | BRG   |

Then set `-DSTRAND_ORDER=<order>` in `[env:holiday]` in `platformio.ini`.

## Step 2: holiday animation + HomeKit

    make flash-holiday

Two triadic animations ported from `homekit-matchstick-sputter`, sharing one primary hue
that drifts around the color wheel (one lap per `HUE_CYCLE_MS`). The other two colors
stay 120 and 240 degrees from it.

- **Rain** (`src/holiday/triadic_rain.h`): soft raindrops fade in and out over a slowly shimmering base.
- **Twinkle** (`src/holiday/triadic_twinkle.h`): LEDs flash out and back in, in the same three colors.

It runs `RAIN_LAPS` laps of rain, crossfades (`FADE_MS`) to twinkle for `TWINKLE_LAPS` laps,
then crossfades back, and repeats. Starts on rain at hue 0.

The first holiday build downloads the pioarduino platform (a few minutes). If it fails with a
`tool-esptoolpy` error, just run the build again.

## HomeKit

A bridge, "Holiday Lights", with two plain on/off lights: "Holiday Lights 1" (CH1) and
"Holiday Lights 2" (CH2). No dimming or color (HomeSpan). Each strand has its own animation,
hue and lap count. Off fades that strand to black over 1 s and pauses it; On fades back in where
it left off. Both power up ON.

1. Flash, then open the serial monitor and press `W` to enter your WiFi SSID and password.
   (Or hold SW1 for 10 s to start the open "Holiday-Setup" AP and use its portal.)
2. In the Home app: Add Accessory, then enter the setup code from `src/holiday/pairing_config.h`.

SW1: tap = crossfade every strand that is on (and not already fading) to the other animation and
restart its lap count; hold 10 s = WiFi setup AP.
Serial `F` = factory reset (erases WiFi and pairing).

## Settings (`[env:holiday]` in platformio.ini)

| Flag | Default | Meaning |
|------|---------|---------|
| `STRAND_ORDER` | `RGB` | LED color order from step 1 |
| `HUE_CYCLE_MS` | `60000` | time for the primary hue to go once around the wheel |
| `RAIN_LAPS` / `TWINKLE_LAPS` | `3` / `3` | hue laps before switching to the other animation |
| `FADE_MS` | `30000` | crossfade length between animations |

`STRAND_LEDS`, `STRAND_PIN` / `STRAND_PIN2` and `STRAND_BRIGHTNESS` are in the shared `[env]` section.
