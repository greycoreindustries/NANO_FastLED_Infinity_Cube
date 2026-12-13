#include <FastLED.h>

// NANO_FastLED_Infinity_Cube
// Arduino Nano, 12-edge infinity cube, 11 LEDs per edge = 132 LEDs, data on D5.
// Optional button on D2 (INPUT_PULLUP, to GND): short press = next effect. Harmless if not wired.
// True-3D effects: every LED is mapped to its real (x, y, z) position on the cube.

#define DATA_PIN    5
#define BUTTON_PIN  2
#define BRIGHTNESS  135       // tweak here (0-255)

#define LEDS_PER_EDGE 11
#define NUM_EDGES     12
#define NUM_LEDS      (LEDS_PER_EDGE * NUM_EDGES)
CRGB leds[NUM_LEDS];

#define EFFECT_MS   19000UL   // time per effect
#define FADE_MS     700       // fade out / fade in length
#define PALETTE_MS  10000UL   // time per palette

const uint8_t NUM_EFFECTS = 8;

// ---------------- Cube geometry ----------------
// Vertices: V0..V3 bottom ring, V4..V7 top ring (z up)
const uint8_t VX[8] PROGMEM = { 255, 255,   0,   0, 255, 255,   0,   0 };
const uint8_t VY[8] PROGMEM = {   0, 255, 255,   0,   0, 255, 255,   0 };
const uint8_t VZ[8] PROGMEM = {   0,   0,   0,   0, 255, 255, 255, 255 };

// Edge e: wiring order start vertex -> end vertex (LED index runs start -> end)
const uint8_t EDGE_A[NUM_EDGES] PROGMEM = { 0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 6, 7 };
const uint8_t EDGE_B[NUM_EDGES] PROGMEM = { 1, 5, 2, 6, 3, 7, 0, 4, 5, 6, 7, 4 };

// Adjacency: for each vertex, its 3 edges (low 4 bits) and the neighbour vertex (high 4 bits)
const uint8_t ADJ[8][3] PROGMEM = {
  { 0 | (1 << 4),  6 | (3 << 4),  7 | (4 << 4) },   // V0
  { 0 | (0 << 4),  1 | (5 << 4),  2 | (2 << 4) },   // V1
  { 2 | (1 << 4),  3 | (6 << 4),  4 | (3 << 4) },   // V2
  { 4 | (2 << 4),  5 | (7 << 4),  6 | (0 << 4) },   // V3
  { 7 | (0 << 4),  8 | (5 << 4), 11 | (7 << 4) },   // V4
  { 1 | (1 << 4),  8 | (4 << 4),  9 | (6 << 4) },   // V5
  { 3 | (2 << 4),  9 | (5 << 4), 10 | (7 << 4) },   // V6
  { 5 | (3 << 4), 10 | (6 << 4), 11 | (4 << 4) }    // V7
};

// Faces: Bottom, Top, Front, Back, Left, Right - 4 edges each, ordered as a loop
const uint8_t FACE_EDGES[6][4] PROGMEM = {
  { 0, 2, 4, 6 },     // bottom
  { 8, 9, 10, 11 },   // top
  { 6, 5, 11, 7 },    // front (y = 0)
  { 2, 3, 9, 1 },     // back  (y = 255)
  { 4, 3, 10, 5 },    // left  (x = 0)
  { 0, 1, 8, 7 }      // right (x = 255)
};

uint8_t ledX[NUM_LEDS], ledY[NUM_LEDS], ledZ[NUM_LEDS];
uint8_t ledAz[NUM_LEDS];   // angle around the vertical axis, 0-255

// ---------------- Palettes (PROGMEM) ----------------
DEFINE_GRADIENT_PALETTE(gpCyber)    { 0,0,0,0,  64,0,60,90,   128,0,220,255,  170,120,0,200,  220,255,0,180,   255,255,220,255 };
DEFINE_GRADIENT_PALETTE(gpSolar)    { 0,0,0,0,  70,90,0,0,    140,230,30,0,   200,255,140,0,  255,255,250,170 };
DEFINE_GRADIENT_PALETTE(gpOcean)    { 0,0,0,8,  70,0,10,70,   140,0,60,160,   200,0,170,210,  255,150,240,255 };
DEFINE_GRADIENT_PALETTE(gpSynth)    { 0,10,0,30, 64,120,0,140, 128,255,0,120, 180,255,80,0,   220,255,0,200,   255,40,0,255 };
DEFINE_GRADIENT_PALETTE(gpMatrix)   { 0,0,0,0,  80,0,40,0,    160,0,180,30,   220,60,255,60,  255,200,255,190 };
DEFINE_GRADIENT_PALETTE(gpGold)     { 0,0,0,0,  70,60,20,0,   150,200,90,0,   210,255,180,20, 255,255,245,170 };
DEFINE_GRADIENT_PALETTE(gpIce)      { 0,0,0,20, 80,0,30,120,  160,0,140,230,  215,120,220,255, 255,255,255,255 };
DEFINE_GRADIENT_PALETTE(gpUltra)    { 0,0,0,0,  80,40,0,80,   160,110,0,200,  215,180,60,255, 255,240,200,255 };
DEFINE_GRADIENT_PALETTE(gpNeon)     { 0,255,0,60, 42,255,0,60, 43,0,255,80,   85,0,255,80,    86,255,240,0,    128,255,240,0, 129,0,120,255, 171,0,120,255, 172,255,90,0, 214,255,90,0, 215,180,0,255, 255,180,0,255 };

const TProgmemRGBGradientPaletteRef PALETTES[] PROGMEM = {
  gpCyber, gpSolar, gpOcean, gpSynth, gpMatrix, gpGold, gpIce, gpUltra, gpNeon
};
const uint8_t NUM_PALETTES = 9;

CRGBPalette16 currentPalette;
CRGBPalette16 targetPalette;
uint8_t palIdx = 0;

uint8_t effect = 0;
uint8_t nextEffect = 0;
uint32_t effectStart = 0, paletteStart = 0;
bool fadingOut = false;
uint8_t fadeLevel = 255;

uint8_t heat[NUM_LEDS];

// ---------------- helpers ----------------
inline CRGB pal(uint8_t i, uint8_t b = 255) {
  return ColorFromPalette(currentPalette, i, b, LINEARBLEND);
}

// add colour c into LED n, scaled (saturating)
inline void addScaled(uint16_t n, CRGB c, uint8_t scale) {
  if (!scale) return;
  c.nscale8(scale);
  leds[n] |= c;
}

// approximate angle (0-255) of vector (dx, dy)
uint8_t angle8(int16_t dx, int16_t dy) {
  uint16_t ax = abs(dx), ay = abs(dy);
  if (ax == 0 && ay == 0) return 0;
  uint8_t a;
  if (ax >= ay) a = (uint32_t)ay * 32 / ax;            // 0..32 (0..45 deg)
  else          a = 64 - (uint32_t)ax * 32 / ay;       // 32..64
  if (dx >= 0) return (dy >= 0) ? a : (uint8_t)(0 - a);
  return (dy >= 0) ? (uint8_t)(128 - a) : (uint8_t)(128 + a);
}

// squared 3D distance between two points (max 3*255^2 = 195075)
inline uint32_t distSq(uint8_t x1, uint8_t y1, uint8_t z1, uint8_t x2, uint8_t y2, uint8_t z2) {
  int16_t dx = (int16_t)x1 - x2, dy = (int16_t)y1 - y2, dz = (int16_t)z1 - z2;
  return (uint32_t)((int32_t)dx * dx) + (uint32_t)((int32_t)dy * dy) + (uint32_t)((int32_t)dz * dz);
}

// integer sqrt for 32-bit input
uint16_t isqrt32(uint32_t n) {
  uint32_t res = 0, bit = 1UL << 30;
  while (bit > n) bit >>= 2;
  while (bit) {
    if (n >= res + bit) { n -= res + bit; res = (res >> 1) + bit; }
    else res >>= 1;
    bit >>= 2;
  }
  return (uint16_t)res;
}

void buildGeometry() {
  for (uint8_t e = 0; e < NUM_EDGES; e++) {
    uint8_t a = pgm_read_byte(&EDGE_A[e]), b = pgm_read_byte(&EDGE_B[e]);
    int16_t ax = pgm_read_byte(&VX[a]), ay = pgm_read_byte(&VY[a]), az = pgm_read_byte(&VZ[a]);
    int16_t bx = pgm_read_byte(&VX[b]), by = pgm_read_byte(&VY[b]), bz = pgm_read_byte(&VZ[b]);
    for (uint8_t i = 0; i < LEDS_PER_EDGE; i++) {
      uint8_t t = (uint16_t)(2 * i + 1) * 255 / 22;   // LEDs sit symmetrically inside the corners
      uint8_t n = e * LEDS_PER_EDGE + i;
      ledX[n] = ax + (int32_t)(bx - ax) * t / 255;
      ledY[n] = ay + (int32_t)(by - ay) * t / 255;
      ledZ[n] = az + (int32_t)(bz - az) * t / 255;
      ledAz[n] = angle8((int16_t)ledX[n] - 128, (int16_t)ledY[n] - 128);
    }
  }
}

void pickNewPalette() {
  uint8_t p = palIdx;
  while (p == palIdx) p = random8(NUM_PALETTES);
  palIdx = p;
  targetPalette = CRGBPalette16((TProgmemRGBGradientPaletteRef)pgm_read_ptr(&PALETTES[palIdx]));
  paletteStart = millis();
}

void resetEffectState();

void startSwitch(uint8_t to) {
  nextEffect = to % NUM_EFFECTS;
  fadingOut = true;
}

// =====================================================================
// 1. Tesseract Energy Walkers - comets that walk the cube graph
// =====================================================================
#define NUM_WALKERS 5
struct Walker { uint8_t edge; uint8_t dir; uint8_t fromV; uint16_t pos; uint8_t hue; };
Walker walkers[NUM_WALKERS];
bool walkersInit = false;
uint32_t lastMove = 0;

// position along an edge in 1/16 LED units: 0 = start vertex side, 176 = end vertex side
#define EDGE_LEN16 176

void walkerEnter(uint8_t wi, uint8_t v, uint8_t prevEdge) {
  Walker &w = walkers[wi];
  // pick one of the two edges at vertex v that is not the one we arrived on
  uint8_t opts[2], k = 0;
  for (uint8_t j = 0; j < 3; j++) {
    uint8_t e = pgm_read_byte(&ADJ[v][j]) & 0x0F;
    if (e != prevEdge && k < 2) opts[k++] = e;
  }
  uint8_t e = opts[random8(k)];
  w.edge = e;
  w.fromV = v;
  if (pgm_read_byte(&EDGE_A[e]) == v) { w.dir = 0; w.pos = 0; }          // startV -> endV
  else                                { w.dir = 1; w.pos = EDGE_LEN16; }  // endV -> startV
}

void walkerInit(uint8_t k) {
  Walker &w = walkers[k];
  w.edge = random8(NUM_EDGES);
  w.dir = random8(2);
  w.pos = random16(EDGE_LEN16);
  w.fromV = pgm_read_byte(w.dir ? &EDGE_B[w.edge] : &EDGE_A[w.edge]);
  w.hue = k * 51;
}

void fxWalkers(uint32_t now) {
  if (!walkersInit) { for (uint8_t k = 0; k < NUM_WALKERS; k++) walkerInit(k); walkersInit = true; lastMove = now; }
  fadeToBlackBy(leds, NUM_LEDS, 48);

  // faint glowing wireframe so the cube structure stays visible
  for (uint16_t n = 0; n < NUM_LEDS; n++) leds[n] |= pal(ledZ[n] / 3 + (now >> 6), 14);

  uint16_t dt = now - lastMove;
  lastMove = now;
  if (dt > 100) dt = 100;
  uint16_t step = (uint32_t)dt * 12 / 100;              // ~7.5 LEDs per second (16 units per LED)
  if (step == 0) step = 1;

  for (uint8_t k = 0; k < NUM_WALKERS; k++) {
    Walker &w = walkers[k];
    uint16_t remain = step;
    while (remain) {
      uint16_t toEnd = w.dir ? w.pos : (EDGE_LEN16 - w.pos);
      if (remain < toEnd) {
        if (w.dir) w.pos -= remain; else w.pos += remain;
        remain = 0;
      } else {
        remain -= toEnd;
        uint8_t arriveV = pgm_read_byte(w.dir ? &EDGE_A[w.edge] : &EDGE_B[w.edge]);
        walkerEnter(k, arriveV, w.edge);
        w.hue += 8;
      }
    }
    // draw head with sub-LED blending. LED i is centred at (i + 0.5) * 16 units.
    int16_t q = (int16_t)w.pos - 8;
    uint8_t e0 = w.edge * LEDS_PER_EDGE;
    CRGB head = blend(pal(w.hue + (now >> 5)), CRGB::White, 110);
    if (q <= 0) {
      leds[e0] |= head;
    } else {
      uint8_t i = q >> 4, frac = (q & 15) << 4;
      if (i < LEDS_PER_EDGE)     leds[e0 + i]     |= blend(CRGB::Black, head, 255 - frac);
      if (i + 1 < LEDS_PER_EDGE) leds[e0 + i + 1] |= blend(CRGB::Black, head, frac);
    }
  }
}

// =====================================================================
// 2. 3D Rotating Scanner Plane
// =====================================================================
void fxScannerPlane(uint32_t now) {
  uint8_t a1 = now >> 5;
  uint8_t a2 = now >> 6;
  int16_t nx = (int16_t)sin8(a1) - 128;
  int16_t ny = (int16_t)cos8(a1) - 128;
  int16_t nz = (int16_t)sin8(a2) - 128;
  // normalise roughly: scale so the largest component is ~64
  int16_t m = max(abs(nx), max(abs(ny), abs(nz)));
  if (m < 1) m = 1;
  nx = nx * 64 / m; ny = ny * 64 / m; nz = nz * 64 / m;
  int16_t offset = ((int16_t)sin8(now >> 4) - 128) * 3 / 2;   // plane slides back and forth

  for (uint16_t n = 0; n < NUM_LEDS; n++) {
    int32_t d = (int32_t)nx * ((int16_t)ledX[n] - 128) + (int32_t)ny * ((int16_t)ledY[n] - 128) + (int32_t)nz * ((int16_t)ledZ[n] - 128);
    d = d / 64 - offset;
    uint16_t ad = abs(d);
    uint8_t b = ad > 60 ? 0 : qsub8(255, ad * 4);
    b = scale8(b, b);
    uint8_t ci = (uint8_t)(d / 2) + (now >> 5);
    leds[n] = pal(ci, 10 + scale8(b, 245));
    if (ad < 8) leds[n] |= CRGB(scale8(255 - ad * 30, 160), scale8(255 - ad * 30, 160), scale8(255 - ad * 30, 160));
  }
}

// =====================================================================
// 3. 3D Corner Shockwaves
// =====================================================================
void fxShockwaves(uint32_t now) {
  static const uint8_t ORDER[8] = { 0, 6, 3, 5, 1, 7, 2, 4 };  // alternating corners (each next is far away)
  uint16_t period = 2600;
  uint8_t wave = (now / period) & 7;
  uint8_t prevWave = (wave + 7) & 7;
  uint16_t ph = now % period;
  uint16_t r  = (uint32_t)ph * 560 / period;            // radius 0..560 (cube diagonal ~441)

  uint8_t c  = ORDER[wave],  cp = ORDER[prevWave];
  uint8_t cx = pgm_read_byte(&VX[c]),  cy = pgm_read_byte(&VY[c]),  cz = pgm_read_byte(&VZ[c]);
  uint8_t px = pgm_read_byte(&VX[cp]), py = pgm_read_byte(&VY[cp]), pz = pgm_read_byte(&VZ[cp]);

  for (uint16_t n = 0; n < NUM_LEDS; n++) {
    uint16_t d  = isqrt32(distSq(ledX[n], ledY[n], ledZ[n], cx, cy, cz));
    uint16_t dp = isqrt32(distSq(ledX[n], ledY[n], ledZ[n], px, py, pz));
    uint8_t b = 0, ci = 0;
    // leading front + trailing harmonics
    int16_t diff = (int16_t)d - r;
    if (diff <= 0 && diff > -140) {
      uint8_t t = 255 + diff * 255 / 140;               // 255 at front fading behind
      b = scale8(t, t);
      uint8_t harm = sin8((uint8_t)(-diff) * 5);          // trailing ripples
      b = scale8(b, 140 + scale8(harm, 115));
      ci = wave * 32 + (uint8_t)(-diff);
    } else if (diff > 0 && diff < 14) {                 // soft glow just ahead
      b = (14 - diff) * 6;
      ci = wave * 32;
    }
    if (ph > period / 2) {                              // older wave from previous corner
      int16_t dfp = (int16_t)dp - (r + 560 - 90);
      if (dfp <= 0 && dfp > -120) {
        uint8_t t = 255 + dfp * 255 / 120;
        uint8_t bb = scale8(scale8(t, t), 150);
        if (bb > b) { b = bb; ci = prevWave * 32 + 128; }
      }
    }
    leds[n] = pal(ci + (now >> 6), qadd8(b, 6));
    if (diff <= 0 && diff > -10) leds[n] |= CRGB(120, 120, 120);   // crisp white-hot front
  }
}

// =====================================================================
// 4. Helix Vortex - counter-rotating spirals around the vertical axis
// =====================================================================
void fxHelix(uint32_t now) {
  uint8_t spin = now >> 4;
  uint8_t spin2 = now / 24;
  for (uint16_t n = 0; n < NUM_LEDS; n++) {
    uint8_t twist = ledZ[n] * 3 / 2;                           // ~1.5 turns of twist bottom -> top
    uint8_t p1 = ledAz[n] * 2 + twist - spin;                  // 2 arms, rotating one way
    uint8_t p2 = (uint8_t)(0 - ledAz[n]) * 2 + twist + spin2;  // counter-rotating arms
    uint8_t b1 = sin8(p1); b1 = scale8(b1, b1); b1 = scale8(b1, b1);
    uint8_t b2 = sin8(p2); b2 = scale8(b2, b2); b2 = scale8(b2, b2);
    leds[n] = pal(p1 + (now >> 6), qadd8(scale8(b1, 255), 8));
    leds[n] |= pal(p2 + 128 + (now >> 6), b2);
  }
}

// =====================================================================
// 5. 3D Rising Cube Fire
// =====================================================================
// Pillars (all run bottom -> top in LED order): 1 (V1), 3 (V2), 5 (V3), 7 (V0)
const uint8_t PILLAR_EDGE[4] PROGMEM = { 1, 3, 5, 7 };
// Bottom edges meeting each pillar's base corner, and top edges meeting its top corner
const uint8_t BASE_EDGES[4][2] PROGMEM = { { 0, 2 }, { 2, 4 }, { 4, 6 }, { 6, 0 } };

void fxFire(uint32_t now) {
  EVERY_N_MILLISECONDS(30) {
    // cool everything
    for (uint16_t n = 0; n < NUM_LEDS; n++) heat[n] = qsub8(heat[n], random8(6, 22));

    // bottom ring: flickering embers
    for (uint8_t e = 0; e < 7; e += 2) {
      uint8_t b0 = e * LEDS_PER_EDGE;
      for (uint8_t i = 0; i < LEDS_PER_EDGE; i++)
        if (random8() < 70) heat[b0 + i] = qadd8(heat[b0 + i], random8(80, 180));
    }

    for (uint8_t p = 0; p < 4; p++) {
      uint8_t pe = pgm_read_byte(&PILLAR_EDGE[p]) * LEDS_PER_EDGE;
      // heat rises up the pillar (index 0 = bottom)
      for (uint8_t i = LEDS_PER_EDGE - 1; i >= 2; i--)
        heat[pe + i] = ((uint16_t)heat[pe + i - 1] + heat[pe + i - 1] + heat[pe + i - 2]) / 3;
      // fed by the embers at its base corner
      uint8_t ea = pgm_read_byte(&BASE_EDGES[p][0]), eb = pgm_read_byte(&BASE_EDGES[p][1]);
      uint8_t va = pgm_read_byte(&EDGE_A[pgm_read_byte(&PILLAR_EDGE[p])]);   // pillar base corner
      // nearest bottom LED on each adjacent bottom edge to this corner
      uint8_t na = (pgm_read_byte(&EDGE_A[ea]) == va) ? ea * LEDS_PER_EDGE : ea * LEDS_PER_EDGE + LEDS_PER_EDGE - 1;
      uint8_t nb = (pgm_read_byte(&EDGE_A[eb]) == va) ? eb * LEDS_PER_EDGE : eb * LEDS_PER_EDGE + LEDS_PER_EDGE - 1;
      uint8_t feed = ((uint16_t)heat[na] + heat[nb]) / 2;
      heat[pe]     = qadd8(feed, random8(40));
      heat[pe + 1] = ((uint16_t)heat[pe + 1] + feed) / 2;
    }

    // top rim: sparks thrown off the pillar tops, drifting along the rim
    for (uint8_t e = 8; e < 12; e++) {
      uint8_t t0 = e * LEDS_PER_EDGE;
      for (int8_t i = LEDS_PER_EDGE - 1; i > 0; i--)
        heat[t0 + i] = ((uint16_t)heat[t0 + i] + heat[t0 + i - 1]) / 2;
      heat[t0] = ((uint16_t)heat[t0] + heat[t0 + LEDS_PER_EDGE - 1]) / 2;
    }
    for (uint8_t p = 0; p < 4; p++) {
      uint8_t topLed = pgm_read_byte(&PILLAR_EDGE[p]) * LEDS_PER_EDGE + LEDS_PER_EDGE - 1;
      if (random8() < 120) {
        // spread the pillar-top heat onto the two rim edges touching that corner
        uint8_t vTop = pgm_read_byte(&EDGE_B[pgm_read_byte(&PILLAR_EDGE[p])]);
        for (uint8_t e = 8; e < 12; e++) {
          if (pgm_read_byte(&EDGE_A[e]) == vTop) heat[e * LEDS_PER_EDGE] = qadd8(heat[e * LEDS_PER_EDGE], heat[topLed] / 2);
          if (pgm_read_byte(&EDGE_B[e]) == vTop) heat[e * LEDS_PER_EDGE + LEDS_PER_EDGE - 1] = qadd8(heat[e * LEDS_PER_EDGE + LEDS_PER_EDGE - 1], heat[topLed] / 2);
        }
      }
    }
    if (random8() < 60) { uint8_t sp = 8 * LEDS_PER_EDGE + random8(44); heat[sp] = qadd8(heat[sp], random8(60, 140)); }
  }
  (void)now;
  for (uint16_t n = 0; n < NUM_LEDS; n++) leds[n] = pal(scale8(heat[n], 240));
}

// =====================================================================
// 6. 3D Interference Plasma
// =====================================================================
void fxPlasma(uint32_t now) {
  uint8_t t1 = now >> 4, t2 = now / 24, t3 = now / 20, t4 = now >> 6;
  for (uint16_t n = 0; n < NUM_LEDS; n++) {
    uint8_t x = ledX[n], y = ledY[n], z = ledZ[n];
    uint16_t v = sin8(x / 2 + t1);
    v += sin8(y / 2 - t2);
    v += sin8(z / 2 + t3);
    v += sin8((x / 3 + y / 3 + z / 3) + t4);
    uint8_t ci = v >> 2;
    uint8_t b = sin8(ci * 2 + t1);
    leds[n] = pal(ci + (now >> 7), 90 + scale8(b, 165));
  }
}

// =====================================================================
// 7. Tesseract Face Pulse
// =====================================================================
// Loop start vertex for each face, used to work out each edge's direction around the loop
const uint8_t FACE_START[6] PROGMEM = { 0, 4, 0, 1, 3, 0 };

void fxFacePulse(uint32_t now) {
  uint16_t period = 3000;
  uint8_t face = (now / period) % 6;
  uint8_t prev = (face + 5) % 6;
  uint16_t ph = now % period;
  uint8_t blendIn = ph < 600 ? ph * 255 / 600 : 255;        // new face fades in
  uint8_t breath = 150 + scale8(sin8(now >> 3), 105);
  uint8_t chase = now >> 3;

  // dim ambient wireframe
  for (uint16_t n = 0; n < NUM_LEDS; n++) leds[n] = pal(ledZ[n] / 4 + face * 40, 12);

  for (uint8_t f = 0; f < 2; f++) {
    uint8_t fc = f ? face : prev;
    uint8_t lvl = f ? blendIn : (255 - blendIn);
    if (!lvl) continue;
    uint8_t v = pgm_read_byte(&FACE_START[fc]);
    for (uint8_t sIdx = 0; sIdx < 4; sIdx++) {
      uint8_t e = pgm_read_byte(&FACE_EDGES[fc][sIdx]);
      bool fwd = pgm_read_byte(&EDGE_A[e]) == v;          // LED order follows the loop?
      for (uint8_t i = 0; i < LEDS_PER_EDGE; i++) {
        uint8_t li = fwd ? i : (LEDS_PER_EDGE - 1 - i);
        uint8_t k = sIdx * LEDS_PER_EDGE + i;              // 0..43 around the face
        uint16_t n = e * LEDS_PER_EDGE + li;
        uint8_t ch;
        if (fc < 2) ch = sin8(k * 6 - chase * 2);          // bottom / top: chase around the square
        else        ch = sin8(ledZ[n] - chase * 2 + k);    // sides: synchronized sweep rising up the face
        ch = scale8(ch, ch); ch = scale8(ch, ch);
        uint8_t b = scale8(qadd8(scale8(breath, 110), scale8(ch, 220)), lvl);
        leds[n] |= pal(fc * 42 + (fc < 2 ? k * 3 : ledZ[n] / 2) + (now >> 5), b);
      }
      // next loop vertex = the far end of this edge
      v = fwd ? pgm_read_byte(&EDGE_B[e]) : pgm_read_byte(&EDGE_A[e]);
    }
  }
}

// =====================================================================
// 8. High-Voltage Lightning Arcs
// =====================================================================
uint8_t boltPath[34];       // LEDs along the bolt, in strike order
uint8_t boltLen = 0;
uint32_t boltStart = 0;
uint32_t nextBolt = 0;
uint8_t boltHue = 0;

void makeBolt(uint32_t now) {
  uint8_t v = random8(8);
  uint8_t target = v ^ 6;            // diagonally opposite corner (all coordinates flipped)
  boltLen = 0;
  for (uint8_t step = 0; step < 3; step++) {
    // choose a random edge from v that moves toward target
    uint8_t cand[3], k = 0, nb[3];
    for (uint8_t j = 0; j < 3; j++) {
      uint8_t a = pgm_read_byte(&ADJ[v][j]);
      uint8_t e = a & 0x0F, u = a >> 4;
      // u is closer to target if it matches target on one more axis than v does
      bool closer = (pgm_read_byte(&VX[u]) == pgm_read_byte(&VX[target]) && pgm_read_byte(&VX[v]) != pgm_read_byte(&VX[target])) ||
                    (pgm_read_byte(&VY[u]) == pgm_read_byte(&VY[target]) && pgm_read_byte(&VY[v]) != pgm_read_byte(&VY[target])) ||
                    (pgm_read_byte(&VZ[u]) == pgm_read_byte(&VZ[target]) && pgm_read_byte(&VZ[v]) != pgm_read_byte(&VZ[target]));
      if (closer) { cand[k] = e; nb[k] = u; k++; }
    }
    uint8_t pick = random8(k);
    uint8_t e = cand[pick];
    if (pgm_read_byte(&EDGE_A[e]) == v) for (uint8_t i = 0; i < LEDS_PER_EDGE; i++) boltPath[boltLen++] = e * LEDS_PER_EDGE + i;
    else                                for (int8_t i = LEDS_PER_EDGE - 1; i >= 0; i--) boltPath[boltLen++] = e * LEDS_PER_EDGE + i;
    if (step < 2) boltPath[boltLen++] = 255;  // corner gap marker (no LED at the vertex)
    v = nb[pick];
  }
  boltStart = now;
  boltHue = random8();
  nextBolt = now + random16(900, 2600);
}

void fxLightning(uint32_t now) {
  if (nextBolt == 0 || now >= nextBolt) makeBolt(now);

  // moody dark-tinted ambient wireframe with slow shimmer
  for (uint16_t n = 0; n < NUM_LEDS; n++) {
    uint8_t sh = sin8(n * 9 + (now >> 4));
    leds[n] = pal(boltHue + 128 + ledZ[n] / 8, 6 + scale8(sh, 14));
  }

  uint32_t age = now - boltStart;
  if (age > 1200) return;
  // multi-strike flicker envelope for the first 260 ms, then phosphor afterglow
  uint8_t env;
  bool strike;
  if (age < 260) {
    strike = (sin8(age * 3) > 90) || (random8() < 60);
    env = strike ? 255 : 40;
  } else {
    strike = false;
    env = 255 - (uint32_t)(age - 260) * 255 / 940;
    env = scale8(env, env);
  }
  uint8_t grow = age < 60 ? (uint16_t)boltLen * age / 60 : boltLen;   // bolt snaps across quickly
  for (uint8_t k = 0; k < grow; k++) {
    uint8_t n = boltPath[k];
    if (n == 255) continue;
    uint8_t jitter = strike ? random8(170, 255) : 220;
    uint8_t b = scale8(env, jitter);
    if (age < 260 && strike) leds[n] |= blend(pal(boltHue), CRGB::White, 170).nscale8(b);
    else                     leds[n] |= pal(boltHue, b);
  }
}

// =====================================================================
void resetEffectState() {
  memset(heat, 0, sizeof(heat));
  walkersInit = false;
  nextBolt = 0;
  FastLED.clear();
}

void runEffect(uint8_t e, uint32_t now) {
  switch (e) {
    case 0: fxWalkers(now); break;
    case 1: fxScannerPlane(now); break;
    case 2: fxShockwaves(now); break;
    case 3: fxHelix(now); break;
    case 4: fxFire(now); break;
    case 5: fxPlasma(now); break;
    case 6: fxFacePulse(now); break;
    default: fxLightning(now); break;
  }
}

void setup() {
  FastLED.addLeds<WS2812B, DATA_PIN, GRB>(leds, NUM_LEDS).setCorrection(TypicalLEDStrip);
  FastLED.setBrightness(BRIGHTNESS);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  random16_set_seed(analogRead(A0) ^ (analogRead(A1) << 5) ^ 0xC0BE);
  buildGeometry();
  palIdx = random8(NUM_PALETTES);
  currentPalette = CRGBPalette16((TProgmemRGBGradientPaletteRef)pgm_read_ptr(&PALETTES[palIdx]));
  targetPalette = currentPalette;
  effect = 0;
  effectStart = paletteStart = millis();
}

void loop() {
  uint32_t now = millis();
  static uint32_t lastFrame = 0;
  if (now - lastFrame < 16) return;       // ~60 fps cap
  lastFrame = now;

  // button: short press -> next effect (debounced)
  static bool btnPrev = true;
  static uint32_t btnTime = 0;
  bool btn = digitalRead(BUTTON_PIN);
  if (btnPrev && !btn && now - btnTime > 250 && !fadingOut) { startSwitch(effect + 1); btnTime = now; }
  btnPrev = btn;

  // auto-cycle effects
  if (!fadingOut && now - effectStart > EFFECT_MS) startSwitch(effect + 1);

  // smooth fade out / in transition
  static uint32_t fadeT = 0;
  static bool fadingIn = false;
  uint16_t step = (uint32_t)255 * (now - fadeT) / FADE_MS;
  if (fadingOut) {
    if (step > 0) { fadeT = now; fadeLevel = qsub8(fadeLevel, max((uint16_t)1, step)); }
    if (fadeLevel == 0) {
      fadingOut = false;
      fadingIn = true;
      effect = nextEffect;
      effectStart = now;
      resetEffectState();
      pickNewPalette();                   // new random palette with each effect change
    }
  } else if (fadingIn) {
    if (step > 0) { fadeT = now; fadeLevel = qadd8(fadeLevel, max((uint16_t)1, step)); }
    if (fadeLevel == 255) fadingIn = false;
  } else {
    fadeT = now;
  }

  if (!fadingOut && !fadingIn && now - paletteStart > PALETTE_MS) pickNewPalette();
  EVERY_N_MILLISECONDS(20) { nblendPaletteTowardPalette(currentPalette, targetPalette, 8); }

  runEffect(effect, now);
  if (fadeLevel < 255) nscale8(leds, NUM_LEDS, fadeLevel);
  FastLED.show();
}
