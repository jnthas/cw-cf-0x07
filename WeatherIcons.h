#pragma once

// ---------------------------------------------------------------------------
// Weather icons - 8x8, fixed RGB565 palette.
//
// The LED matrix over-exposes in the dark, so the global panel brightness stays
// in charge and these colours are deliberately dimmed (blue and white pulled
// down). The caller clears the 8x8 box with bgColor first, then draws only the
// lit pixels, so fgColor does not tint the icon.
//
// Storage: 4 bits per pixel, two pixels per byte, 32 B per icon - 224 B for the
// whole set. Index 0 is transparent, so a zero nibble costs nothing on screen.
//
//   0 .  transparent   5 D  0x39E7  dark cloud
//   1 Y  0xFFE0 sun     6 B  0x1C9F  rain drop
//   2 O  0xFB20 warm    7 C  0x867F  snow / ice
//   3 W  0xC618 bright  8 M  0x52AA  mist
//   4 G  0x632C shadow  9 N  0xCE79  moon
//
// Seven icons only: partly cloudy (WMO 2) and overcast (WMO 3) both resolve to
// ICON_CLOUDY, so keeping separate icons for them cost 64 B for nothing.
//
// The readable source of the packed bytes is in the comment at the end of this
// file - edit it there and re-pack, or edit the nibbles directly: each byte is
// (left pixel << 4) | right pixel, in raster order.
// ---------------------------------------------------------------------------

enum WeatherIconId : uint8_t
{
  ICON_CLEAR_DAY = 0,
  ICON_CLEAR_NIGHT,
  ICON_CLOUDY,
  ICON_RAIN,
  ICON_STORM,
  ICON_SNOW,
  ICON_FOG,
  ICON_COUNT
};

constexpr uint16_t C_TR = 0x0000;
constexpr uint16_t C_Y = 0xFFE0;
constexpr uint16_t C_O = 0xFB20;
constexpr uint16_t C_W = 0xC618;
constexpr uint16_t C_G = 0x632C;
constexpr uint16_t C_D = 0x39E7;
constexpr uint16_t C_B = 0x1C9F;
constexpr uint16_t C_C = 0x867F;
constexpr uint16_t C_M = 0x52AA;
constexpr uint16_t C_N = 0xCE79;

static const uint16_t ICON_PALETTE[10] PROGMEM = {C_TR, C_Y, C_O, C_W, C_G,
                                                  C_D,  C_B, C_C, C_M, C_N};

static const uint8_t WEATHER_ICONS[ICON_COUNT][32] PROGMEM = {
  { // ICON_CLEAR_DAY
    0x00, 0x20, 0x02, 0x00, 0x00, 0x01, 0x10, 0x00,  // rows 0-1
    0x00, 0x11, 0x11, 0x00, 0x20, 0x11, 0x11, 0x02,  // rows 2-3
    0x00, 0x11, 0x11, 0x00, 0x00, 0x01, 0x10, 0x00,  // rows 4-5
    0x00, 0x20, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,  // rows 6-7
  },
  { // ICON_CLEAR_NIGHT
    0x00, 0x00, 0x99, 0x00, 0x00, 0x09, 0x99, 0x00,  // rows 0-1
    0x00, 0x99, 0x90, 0x00, 0x00, 0x99, 0x90, 0x00,  // rows 2-3
    0x00, 0x99, 0x99, 0x00, 0x00, 0x09, 0x99, 0x90,  // rows 4-5
    0x00, 0x00, 0x99, 0x00, 0x00, 0x00, 0x00, 0x00,  // rows 6-7
  },
  { // ICON_CLOUDY
    0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x30, 0x00,  // rows 0-1
    0x00, 0x33, 0x33, 0x00, 0x03, 0x33, 0x33, 0x30,  // rows 2-3
    0x04, 0x44, 0x44, 0x40, 0x00, 0x44, 0x44, 0x00,  // rows 4-5
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // rows 6-7
  },
  { // ICON_RAIN
    0x00, 0x33, 0x33, 0x00, 0x03, 0x33, 0x33, 0x30,  // rows 0-1
    0x04, 0x44, 0x44, 0x40, 0x00, 0x00, 0x00, 0x00,  // rows 2-3
    0x06, 0x00, 0x06, 0x00, 0x60, 0x00, 0x60, 0x00,  // rows 4-5
    0x00, 0x60, 0x00, 0x60, 0x06, 0x00, 0x06, 0x00,  // rows 6-7
  },
  { // ICON_STORM
    0x00, 0x00, 0x11, 0x00, 0x00, 0x01, 0x10, 0x00,  // rows 0-1
    0x00, 0x11, 0x00, 0x00, 0x01, 0x11, 0x11, 0x10,  // rows 2-3
    0x00, 0x00, 0x01, 0x10, 0x00, 0x00, 0x11, 0x00,  // rows 4-5
    0x00, 0x01, 0x10, 0x00, 0x00, 0x11, 0x00, 0x00,  // rows 6-7
  },
  { // ICON_SNOW
    0x00, 0x00, 0x70, 0x00, 0x07, 0x00, 0x30, 0x07,  // rows 0-1
    0x00, 0x70, 0x70, 0x70, 0x00, 0x03, 0x03, 0x00,  // rows 2-3
    0x07, 0x37, 0x07, 0x37, 0x00, 0x03, 0x03, 0x00,  // rows 4-5
    0x00, 0x70, 0x70, 0x70, 0x07, 0x00, 0x30, 0x07,  // rows 6-7
  },
  { // ICON_FOG
    0x00, 0x00, 0x00, 0x00, 0x08, 0x88, 0x88, 0x80,  // rows 0-1
    0x00, 0x00, 0x00, 0x00, 0x88, 0x88, 0x88, 0x00,  // rows 2-3
    0x00, 0x00, 0x00, 0x00, 0x00, 0x88, 0x88, 0x88,  // rows 4-5
    0x00, 0x00, 0x00, 0x00, 0x08, 0x88, 0x88, 0x00,  // rows 6-7
  },
};

template <typename Gfx>
void drawWeatherIcon8x8(Gfx &gfx, int16_t x0, int16_t y0, WeatherIconId id)
{
  const uint8_t *bits = WEATHER_ICONS[static_cast<uint8_t>(id)];
  for (uint8_t i = 0; i < 32; ++i)
  {
    uint8_t b = pgm_read_byte(bits + i);
    uint8_t hi = b >> 4;
    uint8_t lo = b & 0x0F;
    if (hi)
      gfx.drawPixel(x0 + ((i * 2) & 7), y0 + ((i * 2) >> 3), pgm_read_word(&ICON_PALETTE[hi]));
    if (lo)
      gfx.drawPixel(x0 + ((i * 2 + 1) & 7), y0 + ((i * 2 + 1) >> 3), pgm_read_word(&ICON_PALETTE[lo]));
  }
}

// ---------------------------------------------------------------------------
// Readable source (not compiled) - keep in sync with the nibbles above.
//
//   { // ICON_CLEAR_DAY
//     ..O..O..
//     ...YY...
//     ..YYYY..
//     O.YYYY.O
//     ..YYYY..
//     ...YY...
//     ..O..O..
//     ........
//
//   { // ICON_CLEAR_NIGHT
//     ....NN..
//     ...NNN..
//     ..NNN...
//     ..NNN...
//     ..NNNN..
//     ...NNNN.
//     ....NN..
//     ........
//
//   { // ICON_CLOUDY
//     ........
//     ...WW...
//     ..WWWW..
//     .WWWWWW.
//     .GGGGGG.
//     ..GGGG..
//     ........
//     ........
//
//   { // ICON_RAIN
//     ..WWWW..
//     .WWWWWW.
//     .GGGGGG.
//     ........
//     .B...B..
//     B...B...
//     ..B...B.
//     .B...B..
//
//   { // ICON_STORM
//     ....YY..
//     ...YY...
//     ..YY....
//     .YYYYYY.
//     .....YY.
//     ....YY..
//     ...YY...
//     ..YY....
//
//   { // ICON_SNOW
//     ....C...
//     .C..W..C
//     ..C.C.C.
//     ...W.W..
//     .CWC.CWC
//     ...W.W..
//     ..C.C.C.
//     .C..W..C
//
//   { // ICON_FOG
//     ........
//     .MMMMMM.
//     ........
//     MMMMMM..
//     ........
//     ..MMMMMM
//     ........
//     .MMMMM..
// ---------------------------------------------------------------------------
