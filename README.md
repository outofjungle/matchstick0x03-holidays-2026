# Matchstick 0x03: Holidays 2026

50-LED strand on DATA1 (GPIO9), same controller as `matchstick0x03-test`.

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

Triadic rain (`src/holiday/triadic_rain.h`), ported from `homekit-matchstick-sputter`.
The primary hue drifts around the color wheel (one lap per `HUE_CYCLE_MS`, default 3 min),
and the other two raindrop colors stay 120 and 240 degrees away from it.

## HomeKit

The strand is a plain on/off light named "Holiday Lights" (HomeSpan, no dimming or color).
Off fades to black over 1 s and pauses the animation; On fades back in where it left off.
It powers up ON.

1. Flash, then open the serial monitor and press `W` to enter your WiFi SSID and password.
   (Or hold SW1 for 10 s to start the open "Holiday-Setup" AP and use its portal.)
2. In the Home app: Add Accessory, then enter the setup code from `src/holiday/pairing_config.h`
   (or type `Q` in the monitor to print the QR).

SW1: tap = switch animation (when on); hold 10 s = WiFi setup AP.
Serial `F` = factory reset (erases WiFi and pairing).

## Settings (`[env:holiday]` in platformio.ini)

`HUE_CYCLE_MS` (lap time), `RAIN_LAPS` / `TWINKLE_LAPS`, `FADE_MS` (crossfade), `STRAND_ORDER`.
