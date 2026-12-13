# NANO_FastLED_Infinity_Cube

A looping true-3D effects show for a **12-edge NeoPixel (WS2812B) infinity cube** driven by an **Arduino Nano**, built with [FastLED](https://github.com/FastLED/FastLED).

Every LED is mapped to its real (x, y, z) position on the cube, so the effects are drawn in 3D space across all 12 edges.

Eight effects rotate every 19 seconds with smooth 0.7 s fade-out / fade-in transitions. Nine color palettes cross-blend at random every 10 seconds and on every effect change.

## Wiring

| Cube / part | Arduino Nano |
|---|---|
| LED data in | **D5** |
| +5V | 5V |
| GND | GND |
| Optional button (other leg to GND) | **D2** (uses the internal pull-up) |

- LED type: **WS2812B** (NeoPixel), color order **GRB**, with FastLED `TypicalLEDStrip` color correction.
- Layout: **12 edges x 11 LEDs per edge = 132 LEDs**. LED index `edge * 11 + i` runs along each edge from its start vertex to its end vertex; the edge start/end vertices are defined in `EDGE_A` / `EDGE_B` near the top of the sketch.
- Use a 5V supply sized for 132 LEDs and tie all grounds together. Keep brightness in mind: it is set to `BRIGHTNESS 135` (0-255) near the top of the sketch.
- A short press of the optional D2 button skips to the next effect (debounced). The sketch runs fine if no button is wired.
- The random seed is taken from noise on analog pins **A0** and **A1**.

## Effects

1. **Tesseract Energy Walkers** - 5 comets that walk the cube's edges, turning at each corner, over a faint glowing wireframe
2. **3D Rotating Scanner Plane** - a glowing plane that rotates and slides through the cube
3. **3D Corner Shockwaves** - expanding shockwave rings from alternating corners, with trailing ripples and a white-hot front
4. **Helix Vortex** - counter-rotating double-helix spirals around the vertical axis
5. **3D Rising Cube Fire** - embers flicker on the bottom ring, flames climb the 4 pillars and sparks drift along the top rim
6. **3D Interference Plasma** - layered sine waves blended across x, y and z
7. **Tesseract Face Pulse** - faces light up one after another: the top and bottom chase around the square, the sides sweep upward
8. **High-Voltage Lightning Arcs** - flickering bolts that strike from a random corner to the diagonally opposite corner, with an afterglow

## Palettes (randomly cycling)

Cyber, Solar, Ocean, Synth, Matrix, Gold, Ice, Ultra, Neon.

## Upload with Arduino IDE

1. Install the **FastLED** library from **Tools > Manage Libraries...**.
2. Open `NANO_FastLED_Infinity_Cube/NANO_FastLED_Infinity_Cube.ino`.
3. Select **Tools > Board > Arduino AVR Boards > Arduino Nano** and **Processor > ATmega328P** (pick *ATmega328P (Old Bootloader)* if uploads time out on clone boards).
4. Pick your Nano's port under **Tools > Port**, then click **Upload**.

## License

MIT
