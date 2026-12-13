
#include "Clockface.h"
#include "WeatherIcons.h"

unsigned long lastMillis = 0;

// TODO document size
static DynamicJsonDocument doc(32768);

Clockface::Clockface(Adafruit_GFX *display)
{
  _display = display;
  Locator::provide(display);
}

void Clockface::setup(CWDateTime *dateTime)
{
  this->_dateTime = dateTime;
  drawSplashScreen(0xFFE0, "Downloading");

  if (deserializeDefinition()) {
    clockfaceSetup();
  }
}

void Clockface::drawSplashScreen(uint16_t color, const char *msg) {
  
  Locator::getDisplay()->fillRect(0, 0, 64, 64, 0);
  Locator::getDisplay()->drawBitmap(19, 18, CW_ICON_CANVAS, 27, 32, color);
  
  StatusController::getInstance()->printCenter("- Canvas -", 7);
  StatusController::getInstance()->printCenter(msg, 61);
}

void Clockface::update()
{
  // Render animation
  clockfaceLoop();

  // Swap to the night face when the sun goes down (or at the configured hours)
  maybeSwitchFace();

  // Update Date/Time - Using a fixed interval (1000 milliseconds)
  if (millis() - lastMillis >= 1000)
  {
    refreshDateTime();
    lastMillis = millis();
  }

  // Weather / temperature: fetch shortly after the face is drawn, then every 30
  // minutes. Sun mode needs is_day even when the theme has no weather element.
  bool needWeather = (_wx >= 0 || _tx >= 0) ||
                     (_nightMode == 1 && !_nightFile.isEmpty());
  if (needWeather &&
      (_weatherDue || (millis() - _weatherFetchedAt) > 30UL * 60UL * 1000UL))
  {
    refreshWeather();
  }
}

// ---------------------------------------------------------------------------
// Night face
//
// A second description file can replace the day one when it is dark. Two ways
// to decide: the hours range, or the is_day flag that Open-Meteo reports for the
// weather location (so the switch follows the real sunrise/sunset instead of a
// fixed hour). While the flag is still unknown - at boot, or between a reload
// and the next fetch - the hours range is used as a stand-in, so the wrong face
// never sits on screen for long.
// ---------------------------------------------------------------------------
void Clockface::loadNightConfig()
{
  ClockwiseParams *params = ClockwiseParams::getInstance();
  params->load();

  _nightFile = params->nightFile;
  _nightFile.trim();
  if (_nightFile.endsWith(".json"))
    _nightFile.remove(_nightFile.length() - 5);   // the URL adds it back

  _nightMode = params->nightMode;
  _nightStart = params->nightStart % 24;
  _nightEnd = params->nightEnd % 24;

  _nightActive = isNightNow();

  bool usable = !_nightFile.isEmpty() && _nightFile != params->canvasFile;
  _activeFile = (_nightActive && usable) ? _nightFile : params->canvasFile;

  if (!usable)
    _nightActive = false;

  Serial.printf("[Canvas] night face '%s' by %s, hours %02u-%02u -> %s\n",
                _nightFile.isEmpty() ? "-" : _nightFile.c_str(),
                _nightMode ? "sun" : "hours", _nightStart, _nightEnd,
                _nightActive ? "night" : "day");

  // Sun mode has to ask the API for is_day even if the theme draws no weather.
  if (_nightMode == 1 && !_nightFile.isEmpty())
    _weatherDue = true;
}

bool Clockface::isNightNow()
{
  if (_nightFile.isEmpty())
    return false;

  if (_nightMode == 1 && _sunKnown)
    return !_isDay;

  if (_nightStart == _nightEnd)
    return false;                                  // empty range

  int hour = _dateTime ? _dateTime->getHour() : 0;

  return (_nightStart < _nightEnd)
             ? (hour >= _nightStart && hour < _nightEnd)
             : (hour >= _nightStart || hour < _nightEnd);   // wraps midnight
}

void Clockface::maybeSwitchFace()
{
  if (_nightFile.isEmpty())
    return;

  if (millis() - _nightCheckedAt < 2000)
    return;
  _nightCheckedAt = millis();

  bool night = isNightNow();
  if (night == _nightActive)
    return;

  _nightActive = night;
  Serial.printf("[Canvas] switching to the %s face\n", night ? "night" : "day");
  reload();
}

void Clockface::setFont(const char *fontName)
{

  if (strcmp(fontName, "picopixel") == 0)
  {
    Locator::getDisplay()->setFont(&Picopixel);
  }
  else if (strcmp(fontName, "square") == 0)
  {
    Locator::getDisplay()->setFont(&atariFont);
  }
  else if (strcmp(fontName, "big") == 0)
  {
    Locator::getDisplay()->setFont(&hour8pt7b);
  }
  else if (strcmp(fontName, "medium") == 0)
  {
    Locator::getDisplay()->setFont(&minute7pt7b);
  }
  else
  {
    Locator::getDisplay()->setFont();
  }
}

void Clockface::renderText(String text, JsonVariantConst value)
{
  int16_t x1, y1;
  uint16_t w, h;

  setFont(value["font"].as<const char *>());

  Locator::getDisplay()->getTextBounds(text, 0, 0, &x1, &y1, &w, &h);

  // BG Color
  Locator::getDisplay()->fillRect(
      value["x"].as<const uint16_t>() + x1,
      value["y"].as<const uint16_t>() + y1,
      w,
      h,
      value["bgColor"].as<const uint16_t>());

  Locator::getDisplay()->setTextColor(value["fgColor"].as<const uint16_t>());
  Locator::getDisplay()->setCursor(value["x"].as<const uint16_t>(), value["y"].as<const uint16_t>());
  Locator::getDisplay()->print(text);
}

// ---------------------------------------------------------------------------
// Weather element
//
//   { "type": "weather", "x": 0, "y": 44, "fgColor": 65535, "bgColor": 0 }
//
//   "display": "icon"    built-in 8x8 icon (default)
//              "text"    the condition name, 3-5 chars: SUN/MOON/CLOUD/RAIN/
//                        FOG/STORM/SNOW
//              "sprite"  PNGs supplied by the theme, one per condition
//
//   "font":    "glcd"    text mode only
//   "sprites": { "sun": "<base64 PNG>", "moon": …, "cloud": …, "rain": …,
//                "storm": …, "snow": …, "fog": … }
//
//   Two of the nine icons in the table are unreachable by design: partly cloudy
//   (WMO 2) and overcast (WMO 3) both resolve to CLOUD.
//
// Temperature element (independent, same data source):
//
//   { "type": "temperature", "x": 0, "y": 0, "content": "{t}C",
//     "font": "glcd", "fgColor": 65535, "bgColor": 0 }
//
//   {t} is replaced by the rounded value in °C; the default content is "{t}C".
//
// The location comes from the Settings page (ip-api.com), the code and
// temperature from Open-Meteo in the device's own timezone. One fetch per 30
// minutes, performed from update() so a reload never opens two TLS sessions.
// ---------------------------------------------------------------------------
// WMO weather code + Open-Meteo's is_day -> condition.
//
// Partly cloudy (2) and overcast (3) both land on ICON_CLOUDY: three
// near-identical grey clouds are not distinguishable on an 8x8 tile at arm's
// length, so they read as one condition.
static WeatherIconId weatherIndex(uint16_t code, bool isDay)
{
  if (code == 0 || code == 1)
    return isDay ? ICON_CLEAR_DAY : ICON_CLEAR_NIGHT;
  if (code == 45 || code == 48)
    return ICON_FOG;
  if (code >= 95)
    return ICON_STORM;                                   // thunderstorm, before snow
  if ((code >= 71 && code <= 77) || code == 85 || code == 86)
    return ICON_SNOW;                                    // snow fall and snow showers
  if ((code >= 51 && code <= 67) ||                      // drizzle and rain
      (code >= 80 && code <= 82))                        // rain showers
    return ICON_RAIN;
  return ICON_CLOUDY;                                    // 2, 3 and anything else
}

// Text mode needs <= 5 characters per name.
static const char *weatherName(WeatherIconId id)
{
  switch (id)
  {
  case ICON_CLEAR_DAY: return "SUN";      // 3
  case ICON_CLEAR_NIGHT: return "MOON";   // 4
  case ICON_RAIN: return "RAIN";          // 4
  case ICON_STORM: return "STORM";        // 5
  case ICON_SNOW: return "SNOW";          // 4
  case ICON_FOG: return "FOG";            // 3
  default: return "CLOUD";                // 5 - the longest name, by design
  }
}

// Sprite slot: partly cloudy and overcast share the cloud PNG, so seven keys
// cover every condition the mapping can produce.
static uint8_t spriteSlot(WeatherIconId id)
{
  switch (id)
  {
  case ICON_CLEAR_DAY: return 0;    // sun
  case ICON_CLEAR_NIGHT: return 1;  // moon
  case ICON_RAIN: return 3;         // rain
  case ICON_STORM: return 4;        // storm
  case ICON_SNOW: return 5;         // snow
  case ICON_FOG: return 6;          // fog
  default: return 2;                // cloud
  }
}

void Clockface::renderWeather(JsonVariantConst value)
{
  _wx = value["x"].as<const int16_t>();
  _wy = value["y"].as<const int16_t>();
  _wfg = value["fgColor"].as<const uint16_t>();
  _wbg = value["bgColor"].as<const uint16_t>();

  const char *display = value["display"] | "icon";
  _wmode = (strcmp(display, "text") == 0) ? 1 : (strcmp(display, "sprite") == 0 ? 2 : 0);
  _wfont = value["font"] | "glcd";

  static const char *keys[7] = {"sun", "moon", "cloud", "rain", "storm", "snow", "fog"};
  for (uint8_t i = 0; i < 7; i++)
    _wsprite[i] = value["sprites"][keys[i]] | "";

  _wLastW = _wLastH = _wLastTop = 0;

  // Never fetch here: setup() already made one TLS request for the theme, and a
  // second one in the same pass fragments the heap. update() picks this up on
  // the next tick instead.
  _weatherDue = true;
}

// Separate element: the temperature needs no icon, so it has its own position,
// font and format. {t} is replaced by the rounded value in °C.
void Clockface::renderTemperature(JsonVariantConst value)
{
  _tx = value["x"].as<const int16_t>();
  _ty = value["y"].as<const int16_t>();
  _tfg = value["fgColor"].as<const uint16_t>();
  _tbg = value["bgColor"].as<const uint16_t>();
  _tfont = value["font"] | "glcd";
  _tcontent = value["content"] | "{t}C";

  _tLastW = _tLastH = _tLastTop = 0;

  _weatherDue = true;
}

bool Clockface::fetchWeatherCode(uint16_t &code)
{
  ClockwiseParams::getInstance()->load();
  String lat = ClockwiseParams::getInstance()->weatherLat;
  String lon = ClockwiseParams::getInstance()->weatherLon;

  if (lat.isEmpty() || lon.isEmpty())
  {
    Serial.println("[Weather] no location - set it in the settings page");
    return false;
  }

  String tz = ClockwiseParams::getInstance()->timeZone;
  tz.replace("/", "%2F");

  String path = String("/v1/forecast?latitude=") + lat + "&longitude=" + lon +
                "&current=weather_code,temperature_2m,is_day&timezone=" + tz;

  WiFiClientSecure net;
  ClockwiseHttpClient::getInstance()->httpGet(&net, "api.open-meteo.com", path.c_str(), 443);

  String body;
  unsigned long start = millis();
  while (millis() - start < 6000)
  {
    while (net.available())
      body += (char)net.read();
    if (!net.connected() && !net.available())
      break;
  }
  net.stop();

  // Parse only inside the "current" object: "current_units" also contains
  // "temperature_2m":"°C" and "weather_code":"wmo code", and matching those
  // would report 0 for both.
  int c = body.indexOf("\"current\":");
  String current = (c >= 0) ? body.substring(c) : body;

  int i = current.indexOf("\"weather_code\":");
  if (i < 0)
  {
    Serial.println("[Weather] weather_code missing in the response");
    return false;
  }

  code = (uint16_t)current.substring(i + 15).toInt();

  // is_day tells a clear sky at noon from a clear sky at midnight; without it a
  // 20:00 clear sky would still draw the sun. Fall back to the local hour only
  // if the field is missing from the response.
  int k = current.indexOf("\"is_day\":");
  if (k >= 0)
  {
    _isDay = current.substring(k + 9).toInt() != 0;
    _sunKnown = true;
  }
  else
  {
    int hour = _dateTime ? _dateTime->getHour() : 12;
    _isDay = (hour >= 6 && hour < 19);
  }

  int j = current.indexOf("\"temperature_2m\":");
  if (j >= 0)
    _weatherTemp = (int8_t)roundf(current.substring(j + 17).toFloat());
  else
    _weatherTemp = -128;

  Serial.printf("[Weather] code %u, %d C, %s\n", (unsigned)code, (int)_weatherTemp,
                _isDay ? "day" : "night");
  return true;
}

void Clockface::drawWeatherIcon(uint16_t code)
{
  if (_wx < 0)
    return;

  Adafruit_GFX *display = Locator::getDisplay();
  display->fillRect(_wx, _wy, 8, 8, _wbg);

  if (code == 0xFFFF)
    return;

  drawWeatherIcon8x8(*display, _wx, _wy, weatherIndex(code, _isDay));
}

// "text" mode: the condition name, 3-5 characters (SUN / MOON / CLOUD / RAIN /
// FOG / STORM / SNOW).
void Clockface::drawWeatherText()
{
  Adafruit_GFX *display = Locator::getDisplay();

  if (_wLastW > 0)
    display->fillRect(_wx, _wLastTop, _wLastW, _wLastH, _wbg);

  if (_weatherCode == 0xFFFF)
    return;

  String s = weatherName(weatherIndex(_weatherCode, _isDay));

  setFont(_wfont.c_str());

  int16_t x1, y1;
  uint16_t w, h;
  display->getTextBounds(s, _wx, _wy, &x1, &y1, &w, &h);
  display->fillRect(_wx + x1, _wy + y1, w, h, _wbg);
  display->setTextColor(_wfg);
  display->setCursor(_wx, _wy);
  display->print(s);

  _wLastW = w;
  _wLastH = h;
  _wLastTop = _wy + y1;
}

void Clockface::drawTemperature()
{
  if (_tx < 0)
    return;

  Adafruit_GFX *display = Locator::getDisplay();

  if (_tLastW > 0)
    display->fillRect(_tx, _tLastTop, _tLastW, _tLastH, _tbg);

  if (_weatherTemp == -128)
    return;

  String s = _tcontent;
  s.replace("{t}", String((int)_weatherTemp));

  setFont(_tfont.c_str());

  int16_t x1, y1;
  uint16_t w, h;
  display->getTextBounds(s, _tx, _ty, &x1, &y1, &w, &h);
  display->fillRect(_tx + x1, _ty + y1, w, h, _tbg);
  display->setTextColor(_tfg);
  display->setCursor(_tx, _ty);
  display->print(s);

  _tLastW = w;
  _tLastH = h;
  _tLastTop = _ty + y1;
}

// "sprite" mode: the theme supplies one PNG per condition.
void Clockface::drawWeatherSprite()
{
  if (_weatherCode == 0xFFFF)
    return;

  uint8_t slot = spriteSlot(weatherIndex(_weatherCode, _isDay));
  if (_wsprite[slot].length() == 0)
  {
    drawWeatherIcon(_weatherCode);      // fall back to the built-in icon
    return;
  }

  renderImage(_wsprite[slot].c_str(), _wx, _wy);
}

void Clockface::drawWeather()
{
  if (_wx < 0)
    return;

  switch (_wmode)
  {
  case 1:
    drawWeatherText();
    break;
  case 2:
    drawWeatherSprite();
    break;
  default:
    drawWeatherIcon(_weatherCode);
    break;
  }
}

void Clockface::refreshWeather()
{
  uint16_t code;
  if (fetchWeatherCode(code))
    _weatherCode = code;

  _weatherFetchedAt = millis();   // also backs off after a failure
  _weatherDue = false;

  drawWeather();
  drawTemperature();
}

// Re-fetch and re-render the current theme without rebooting. Keeps the same
// object (no reallocation); the sprite vector and the weather cache start clean.
void Clockface::reload()
{
  sprites.clear();
  _wx = _wy = -1;
  _tx = _ty = -1;
  _weatherCode = 0xFFFF;
  _weatherTemp = -128;
  _weatherFetchedAt = 0;
  _weatherDue = true;

  drawSplashScreen(0xFFE0, "Reloading");

  if (deserializeDefinition())
    clockfaceSetup();
}

void Clockface::refreshDateTime()
{

  JsonArrayConst elements = doc["setup"].as<JsonArrayConst>();
  for (JsonVariantConst value : elements)
  {
    const char *type = value["type"].as<const char *>();

    if (strcmp(type, "datetime") == 0)
    {
      renderText(_dateTime->getFormattedTime(value["content"].as<const char *>()), value);
    }
  }
}

void Clockface::clockfaceSetup()
{

  // Clear screen
  Locator::getDisplay()->fillRect(0, 0, 64, 64, doc["bgColor"].as<const uint16_t>());

  delay = doc["delay"].as<const uint16_t>();

  // Draw static elements
  renderElements(doc["setup"].as<JsonArrayConst>());

  // Draw Date/Time
  refreshDateTime();

  // Create sprites
  createSprites();
}

void Clockface::createSprites()
{
  JsonArrayConst elements = doc["loop"].as<JsonArrayConst>();
  uint8_t width = 0;
  uint8_t height = 0;

  for (JsonVariantConst value : elements)
  {
    const char *type = value["type"].as<const char *>();

    if (strcmp(type, "sprite") == 0)
    {
      uint8_t ref = value["sprite"].as<const uint8_t>();

      std::shared_ptr<CustomSprite> s = std::make_shared<CustomSprite>(value["x"].as<const int8_t>(), value["y"].as<const int8_t>());

      getImageDimensions(doc["sprites"][ref][0]["image"].as<const char *>(), width, height);

      s.get()->_spriteReference = value["sprite"].as<const uint8_t>();
      s.get()->_totalFrames = doc["sprites"][ref].size();
      s.get()->setDimensions(width, height);
      sprites.push_back(s);
    }
  }
}

void Clockface::handleSpriteAnimation(std::shared_ptr<CustomSprite>& sprite) {
    uint8_t totalFrames = sprite->_totalFrames;
    uint32_t loopDelay = doc["loop"][sprite->_spriteReference]["loopDelay"].as<uint32_t>() ?: delay;
    uint16_t frameDelay = doc["loop"][sprite->_spriteReference]["frameDelay"].as<uint16_t>() ?: delay;

    if (millis() - sprite->_lastMillisSpriteFrames >= frameDelay && sprite->_currentFrameCount < totalFrames) {
        sprite->incFrame();

        // handle sprite movement
        handleSpriteMovement(sprite);

        // Render the frame of the sprite
        renderImage(doc["sprites"][sprite->_spriteReference][sprite->_currentFrame]["image"].as<const char *>(), sprite->getX(), sprite->getY());

        sprite->_currentFrameCount += 1;
        sprite->_lastMillisSpriteFrames = millis();
    }

    if (millis() - sprite->_lastResetTime >= loopDelay) {
        unsigned long currentMillis = millis();
        unsigned long currentSecond = _dateTime->getSecond();

        if ((currentSecond * 1000) % loopDelay == 0) {
            sprite->_currentFrameCount = 0;
            sprite->_lastResetTime = currentMillis;
        }
    }
}

void Clockface::handleSpriteMovement(std::shared_ptr<CustomSprite>& sprite) {
    unsigned long moveStartTime = doc["loop"][sprite->_spriteReference]["moveStartTime"].as<unsigned long>() ?: 1;
    unsigned long moveDuration = doc["loop"][sprite->_spriteReference]["moveDuration"].as<unsigned long>() ?: 0;
    int8_t moveInitialX = doc["loop"][sprite->_spriteReference]["x"].as<int8_t>() ?:0;
    int8_t moveInitialY = doc["loop"][sprite->_spriteReference]["y"].as<int8_t>() ?: 0;
    int8_t moveTargetX = doc["loop"][sprite->_spriteReference]["moveTargetX"].as<int8_t>() ?: -1;
    int8_t moveTargetY = doc["loop"][sprite->_spriteReference]["moveTargetY"].as<int8_t>() ?: -1;
    bool shouldReturnToOrigin = doc["loop"][sprite->_spriteReference]["shouldReturnToOrigin"].as<bool>() ?: false;

    // Check if the sprite is moving
    if (sprite->isMoving()) {
        unsigned long currentTime = millis();
        unsigned long elapsedTime = currentTime - sprite->_moveStartTime;
        float progress = (static_cast<float>(elapsedTime) / sprite->_moveDuration);

        int8_t oldX = sprite->getX();
        int8_t oldY = sprite->getY();
        int8_t newX = sprite->lerp(sprite->_moveInitialX, sprite->_moveTargetX, progress);
        int8_t newY = sprite->lerp(sprite->_moveInitialY, sprite->_moveTargetY, progress);
        int8_t originX = min(oldX, newX);
        int8_t originY = min(oldY, newY);
        int8_t drawWidth = sprite->getWidth() + max(oldX, newX) - originX;
        int8_t drawHeight = sprite->getHeight() + max(oldY, newY) - originY;

        // Erase the previous position
        Locator::getDisplay()->fillRect(
            originX,
            originY,
            drawWidth,
            drawHeight,
            doc["bgColor"].as<const uint16_t>());

        if (progress <= 1) {
            // Update the sprite's position
            sprite->setX(newX);
            sprite->setY(newY);

        } else if (sprite->shouldReturnToOrigin()) {
            // Movement is complete
            sprite->setX(sprite->_moveTargetX);
            sprite->setY(sprite->_moveTargetY);

            if (!sprite->_isReversing) {
                sprite->reverseMoving(moveInitialX, moveInitialY);
            }
        } else {
            sprite->stopMoving();
        }
    }

    if ((moveDuration > 0 && (moveTargetX > -1 || moveTargetY > -1)) && (millis() - sprite->_lastResetMoveTime >= moveStartTime)) {
        unsigned long currentMillis = millis();
        unsigned long currentSecond = _dateTime->getSecond();

        if ((currentSecond * 1000) % moveStartTime == 0) {
            sprite->_lastResetMoveTime = currentMillis;
            sprite->startMoving(moveTargetX, moveTargetY, moveDuration, shouldReturnToOrigin);
        }
    }
}

void Clockface::clockfaceLoop() {
    if (sprites.empty()) {
        return;
    }

    for (auto& sprite : sprites) {
        handleSpriteAnimation(sprite);
    }
}

void Clockface::renderElements(JsonArrayConst elements)
{
  for (JsonVariantConst value : elements)
  {
    const char *type = value["type"].as<const char *>();

    if (strcmp(type, "text") == 0)
    {
      renderText(value["content"].as<const char *>(), value);
    }
    else if (strcmp(type, "weather") == 0)
    {
      renderWeather(value);
    }
    else if (strcmp(type, "temperature") == 0)
    {
      renderTemperature(value);
    }
    else if (strcmp(type, "fillrect") == 0)
    {
      Locator::getDisplay()->fillRect(
          value["x"].as<const uint16_t>(),
          value["y"].as<const uint16_t>(),
          value["width"].as<const uint16_t>(),
          value["height"].as<const uint16_t>(),
          value["color"].as<const uint16_t>());
    }
    else if (strcmp(type, "rect") == 0)
    {
      Locator::getDisplay()->drawRect(
          value["x"].as<const uint16_t>(),
          value["y"].as<const uint16_t>(),
          value["width"].as<const uint16_t>(),
          value["height"].as<const uint16_t>(),
          value["color"].as<const uint16_t>());
    }
    else if (strcmp(type, "line") == 0)
    {
      Locator::getDisplay()->drawLine(
          value["x"].as<const uint16_t>(),
          value["y"].as<const uint16_t>(),
          value["x1"].as<const uint16_t>(),
          value["y1"].as<const uint16_t>(),
          value["color"].as<const uint16_t>());
    }
    else if (strcmp(type, "image") == 0)
    {
      renderImage(value["image"].as<const char *>(), value["x"].as<const uint8_t>(), value["y"].as<const uint8_t>());
    }
  }
}

bool Clockface::deserializeDefinition()
{
  WiFiClientSecure client;

  loadNightConfig();

  if (ClockwiseParams::getInstance()->canvasServer.isEmpty() || _activeFile.isEmpty()) {
    drawSplashScreen(0xC904, "Params werent set");
    return false;
  }


  String server = ClockwiseParams::getInstance()->canvasServer;
  String name = _activeFile;
  uint16_t port = 4443;

  // The address may be a bare host ("raw.githubusercontent.com") or a host plus
  // the path of any Clock Club fork, e.g.
  //   raw.githubusercontent.com/<user>/clock-club/refs/heads/main/shared
  // A full https:// URL and a trailing slash are tolerated too.
  server.trim();
  server.replace("https://", "");
  server.replace("http://", "");

  while (server.endsWith("/"))
    server.remove(server.length() - 1);

  String host = server;
  String file;

  int slash = server.indexOf('/');
  if (slash >= 0)
  {
    host = server.substring(0, slash);
    file = server.substring(slash);
  }

  if (host.startsWith("raw.") || host.endsWith("raw.githubusercontent.com"))
    port = 443;

  if (file.endsWith(".json"))
  {
    // the address already points at a descriptor file, use it as is
  }
  else
  {
    // Bare host keeps the original behaviour: the community repo for GitHub,
    // and a plain file name for a local server.
    if (file.isEmpty() && port == 443)
      file = "/jnthas/clock-club/main/shared";

    file += "/" + name + ".json";
  }

  ClockwiseHttpClient::getInstance()->httpGet(&client, host.c_str(), file.c_str(), port);
  
  DeserializationError error = deserializeJson(doc, client);
  if (error)
  {
    drawSplashScreen(0xC904, "Error! Check logs");

    Serial.print("deserializeJson() failed: ");
    Serial.println(error.c_str());
    client.stop();
    return false;
  }

  //TODO check if json is valid

  Serial.printf("[Canvas] Building clockface '%s' by %s, version %d\n", doc["name"].as<const char *>(), doc["author"].as<const char *>(), doc["version"].as<const uint16_t>());
  client.stop();
  return true;
}
