#pragma once

#include <Arduino.h>

#include <Adafruit_GFX.h>
#include <Locator.h>
#include <ArduinoJson.h>
#include <vector>
#include <CWPreferences.h>
#include <StatusController.h>

// Commons
#include "IClockface.h"
#include "Icons.h"
#include "picopixel.h"
#include "fonts/atari.h"
#include "fonts/hour8pt7b.h"
#include "fonts/minute7pt7b.h"
#include "PNGRender.h"
#include "CustomSprite.h"
#include "CWHttpClient.h"

#define CLOCKFACE_NAME "cw-cf-0x07"

const uint8_t CW_ICON_CANVAS[] PROGMEM = { 
	0x00, 0x0e, 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 
	0x00, 0x3f, 0x80, 0x00, 0x00, 0x40, 0x40, 0x00, 0x1f, 0xc0, 0x7f, 0x00, 0x20, 0x3f, 0x80, 0x80, 
	0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 
	0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 
	0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 0x20, 0x00, 0x00, 0x80, 
	0x20, 0x00, 0x00, 0x80, 0x7f, 0xff, 0xff, 0xc0, 0x80, 0x00, 0x00, 0x20, 0x7f, 0xff, 0xff, 0xc0, 
	0x0e, 0x1f, 0x0e, 0x00, 0x0e, 0x1f, 0x0e, 0x00, 0x1f, 0xff, 0xff, 0x00, 0x1e, 0x1f, 0x0f, 0x00, 
	0x3f, 0xff, 0xff, 0x80, 0x3c, 0x1f, 0x07, 0x80, 0x3c, 0x1f, 0x07, 0x80, 0x18, 0x0e, 0x03, 0x00
};

class Clockface : public IClockface
{
private:
  Adafruit_GFX *_display;
  CWDateTime *_dateTime;
  uint16_t delay;

  void setFont(const char *fontName);
  bool deserializeDefinition();
  void clockfaceSetup();
  void clockfaceLoop();
  void renderElements(JsonArrayConst elements);
  void renderText(String text, JsonVariantConst value);
  void renderWeather(JsonVariantConst value);
  void renderTemperature(JsonVariantConst value);
  bool fetchWeatherCode(uint16_t &code);
  void drawWeatherIcon(uint16_t code);
  void drawWeatherText();
  void drawWeatherSprite();
  void drawWeather();
  void drawTemperature();
  void refreshWeather();
  void loadNightConfig();
  bool isNightNow();
  void maybeSwitchFace();
  void createSprites();
  void refreshDateTime();
  void drawSplashScreen(uint16_t color, const char *msg);
  void handleSpriteAnimation(std::shared_ptr<CustomSprite> &sprite);
  void handleSpriteMovement(std::shared_ptr<CustomSprite> &sprite);

  std::vector<std::shared_ptr<CustomSprite>> sprites;

  // weather element state (last drawn position + cached code)
  int16_t _wx = -1, _wy = -1;
  uint16_t _wfg = 0xFFFF, _wbg = 0;
  uint16_t _weatherCode = 0xFFFF;
  int8_t _weatherTemp = -128;        // rounded °C, -128 = unknown
  bool _isDay = true;                // Open-Meteo current.is_day
  bool _sunKnown = false;            // is_day seen at least once (survives reload)
  unsigned long _weatherFetchedAt = 0;
  bool _weatherDue = false;
  uint8_t _wmode = 0;                // 0 icon, 1 text (condition name), 2 sprite
  String _wfont;
  String _wsprite[7];                // sun, moon, cloud, rain, storm, snow, fog
  int16_t _wLastW = 0, _wLastH = 0, _wLastTop = 0;
  // separate temperature element
  int16_t _tx = -1, _ty = -1;
  uint16_t _tfg = 0xFFFF, _tbg = 0;
  String _tfont;
  String _tcontent;
  int16_t _tLastW = 0, _tLastH = 0, _tLastTop = 0;
  // night face: a second description file shown when it is dark
  String _activeFile;                // canvasFile, or nightFile when active
  String _nightFile;
  uint8_t _nightMode = 0;            // 0 by hours, 1 by is_day
  uint8_t _nightStart = 19, _nightEnd = 7;
  bool _nightActive = false;
  uint32_t _nightCheckedAt = 0;

public:
  Clockface(Adafruit_GFX *display);
  void setup(CWDateTime *dateTime);
  void update();
  void reload();
};
