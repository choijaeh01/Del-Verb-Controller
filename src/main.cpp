#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP32_Host_MIDI.h>
#include <Preferences.h>
#include <USBConnection.h>
#include <WebServer.h>
#include <Network.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_io_expander.hpp>
#include <math.h>

#ifndef DELVERB_ENABLE_BLE_MIDI
#define DELVERB_ENABLE_BLE_MIDI 0
#endif

#if DELVERB_ENABLE_BLE_MIDI
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#include <BLEDevice.h>
#include <BLERemoteCharacteristic.h>
#include <BLERemoteService.h>
#include <BLEScan.h>
#include <BLEUtils.h>
#endif

#if DELVERB_ENABLE_DISPLAY
#include <esp_display_panel.hpp>
#endif

#include "DefaultConfig.h"
#include "WebIndex.h"

namespace {

constexpr uint8_t I2C_SDA = 8;
constexpr uint8_t I2C_SCL = 9;
constexpr uint8_t DI0_PIN = 0;
constexpr uint8_t DI1_PIN = 5;
constexpr uint16_t DEBOUNCE_MS = 25;
constexpr uint16_t DOUBLE_MS = 330;
constexpr uint16_t LONG_MS = 800;
constexpr uint16_t BOTH_WINDOW_MS = 120;
constexpr uint16_t TOUCH_TAP_COOLDOWN_MS = 500;
constexpr uint16_t TOUCH_RELEASE_DEBOUNCE_MS = 140;
constexpr uint16_t SCENE_TOAST_MS = 1000;
constexpr uint16_t SETTINGS_LONG_PRESS_MS = 800;
constexpr uint16_t ALGORITHM_DELAY_MS = 110;
constexpr uint16_t MIN_CC_DELAY_MS = 50;
constexpr uint8_t INPUT_LOG_CAPACITY = 96;
constexpr uint8_t SCENE_HISTORY_CAPACITY = 16;
constexpr char AP_SSID[] = "DelVerb-Ctrl";
constexpr char AP_PASS[] = "delverbctrl";
constexpr char BLE_MIDI_TARGET_NAME[] = "FootCtrlPlus";
constexpr char BLE_MIDI_SERVICE_UUID[] = "03b80e5a-ea5a-11e2-9e96-0800200c9a66";
constexpr char BLE_MIDI_CHARACTERISTIC_UUID[] = "7772e5db-3868-4112-a1a9-f2669d106bf3";
constexpr uint32_t BLE_SCAN_INTERVAL_MS = 5000;
constexpr uint32_t BLE_SCAN_SECONDS = 2;

const char *GESTURES[] = {
    "di0_single",
    "di0_double",
    "di0_long",
    "di1_single",
    "di1_double",
    "di1_long",
    "both_press",
};

const int EDITABLE_CCS[] = {14, 15, 22, 23, 24, 26, 27, 28};
constexpr int GESTURE_COUNT = sizeof(GESTURES) / sizeof(GESTURES[0]);
constexpr int EDITABLE_CC_COUNT = sizeof(EDITABLE_CCS) / sizeof(EDITABLE_CCS[0]);
constexpr int MAX_SCENES = 16;
constexpr int MAX_STEPS = 16;

Preferences prefs;
WebServer server(80);
JsonDocument configDoc;
USBConnection usbHost;
esp_expander::Base *switchExpander = nullptr;
esp_expander::CH422G *ownedExpander = nullptr;

String lastSceneName = "-";
String lastGesture = "-";
String lastError = "";
String toastSceneName = "-";
String toastDelayName = "-";
String toastReverbName = "-";
bool midiReady = false;
bool inputReady = false;
bool displayReady = false;
uint32_t lastStatusPaint = 0;
uint32_t toastUntil = 0;
int16_t lastCcValues[128];
bool draftActive = false;
bool draftDirty = false;
int draftSceneIndex = -1;
int16_t draftCcValues[128];
enum class PickerMode : uint8_t {
    None,
    Delay,
    Reverb,
    Scene,
    Settings,
    SettingsMap,
};
PickerMode pickerMode = PickerMode::None;
int sceneHistory[SCENE_HISTORY_CAPACITY];
uint8_t sceneHistoryCount = 0;
int8_t sceneHistoryCursor = -1;
int lastSceneIndex = -1;
bool bleMidiReady = false;
bool bleMidiConnected = false;
bool bleMidiHasStoredDevice = false;
bool bleMidiScanning = false;
bool bleMidiCandidateFound = false;
String bleMidiStoredAddress = "";
String bleMidiCandidateAddress = "";
String bleMidiConnectedAddress = "";
String bleMidiDeviceName = "-";
uint32_t lastBleScanAt = 0;

#if DELVERB_ENABLE_BLE_MIDI
BLEClient *bleMidiClient = nullptr;
esp_ble_addr_type_t bleMidiCandidateAddressType = BLE_ADDR_TYPE_PUBLIC;
#endif

String previousSceneHint();
String nextSceneHint();
String sceneNameForIndex(int sceneIndex);
void paintStatus(bool force);
void persistConfig();
bool inRect(int x, int y, int left, int top, int right, int bottom);
bool runPreviousScene(const char *source);
bool runNextScene(const char *source);
bool runScene(int sceneIndex, const char *source);

#if DELVERB_ENABLE_DISPLAY
esp_panel::board::Board *panelBoard = nullptr;
esp_panel::drivers::LCD *lcd = nullptr;
esp_panel::drivers::Touch *touch = nullptr;
uint16_t *safeBuffer = nullptr;
int editPopupCc = -1;
bool sliderDragging = false;
int settingsEditGesture = -1;
constexpr int LCD_W = 800;
constexpr int LCD_H = 480;
constexpr int SAFE_X = LCD_W * 2 / 5;
constexpr int SAFE_W = LCD_W - SAFE_X;
constexpr int SAFE_H = LCD_H;
constexpr int KNOB_TOUCH_RADIUS = 58;
constexpr int TOUCH_TAP_MOVE_LIMIT = 26;
constexpr int TOUCH_LONG_MOVE_LIMIT = 82;
constexpr int TOUCH_MOVE_PIXELS_PER_STEP = 20;
constexpr int POINTER_MARK_RADIUS = 4;
#endif

bool isAllowedCc(int cc)
{
    switch (cc) {
    case 0:
    case 12:
    case 13:
    case 14:
    case 15:
    case 19:
    case 20:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
        return true;
    default:
        return false;
    }
}

bool isEditableCc(int cc)
{
    for (int i = 0; i < EDITABLE_CC_COUNT; i++) {
        if (EDITABLE_CCS[i] == cc) {
            return true;
        }
    }
    return false;
}

bool isAlgorithmCc(int cc)
{
    return cc == 14 || cc == 15;
}

int normalizedDelayForCc(int cc, int delayMs)
{
    return isAlgorithmCc(cc) ? ALGORITHM_DELAY_MS : max(delayMs, static_cast<int>(MIN_CC_DELAY_MS));
}

bool isSwitchGestureSource(const char *source)
{
    if (source == nullptr) {
        return false;
    }
    for (int i = 0; i < GESTURE_COUNT; i++) {
        if (strcmp(source, GESTURES[i]) == 0) {
            return true;
        }
    }
    return false;
}

bool validateMapping(JsonVariantConst mappedScene, const char *gesture, int sceneTotal, String &error)
{
    if (mappedScene.is<int>()) {
        int sceneIndex = mappedScene.as<int>();
        if (sceneIndex < 0 || sceneIndex >= sceneTotal) {
            error = String("invalid scene mapping for ") + gesture;
            return false;
        }
        return true;
    }

    if (!mappedScene.is<JsonObjectConst>()) {
        error = String("invalid mapping ") + gesture;
        return false;
    }

    JsonObjectConst mapping = mappedScene.as<JsonObjectConst>();
    const char *action = mapping["action"] | "";
    if (strcmp(action, "none") == 0 || strcmp(action, "previous") == 0 || strcmp(action, "next") == 0) {
        return true;
    }
    if (strcmp(action, "scene") == 0) {
        JsonVariantConst mappedIndex = mapping["scene"];
        if (!mappedIndex.is<int>()) {
            error = String("scene mapping requires scene for ") + gesture;
            return false;
        }
        int sceneIndex = mappedIndex.as<int>();
        if (sceneIndex < 0 || sceneIndex >= sceneTotal) {
            error = String("invalid scene mapping for ") + gesture;
            return false;
        }
        return true;
    }

    error = String("unsupported mapping action for ") + gesture;
    return false;
}

bool validateBleConfig(JsonVariantConst ble, int sceneTotal, String &error)
{
    if (ble.isNull()) {
        return true;
    }
    if (!ble.is<JsonObjectConst>()) {
        error = "ble must be an object";
        return false;
    }

    JsonObjectConst obj = ble.as<JsonObjectConst>();
    const char *deviceName = obj["deviceName"] | "";
    if (strlen(deviceName) == 0 || strlen(deviceName) > 31) {
        error = "ble.deviceName must be 1-31 chars";
        return false;
    }

    JsonObjectConst pcMappings = obj["pcMappings"];
    if (pcMappings.isNull()) {
        return true;
    }
    for (JsonPairConst kv : pcMappings) {
        const char *key = kv.key().c_str();
        char *end = nullptr;
        long program = strtol(key, &end, 10);
        if (key[0] == '\0' || end == nullptr || *end != '\0' || program < 0 || program > 127) {
            error = String("invalid BLE program ") + key;
            return false;
        }
        if (!validateMapping(kv.value(), key, sceneTotal, error)) {
            return false;
        }
    }
    return true;
}

bool validateConfig(JsonVariantConst root, String &error)
{
    if (!root.is<JsonObjectConst>()) {
        error = "config root must be an object";
        return false;
    }
    int version = root["version"] | 0;
    if (version != 1) {
        error = "version must be 1";
        return false;
    }
    int channel = root["midiChannel"] | 0;
    if (channel < 1 || channel > 16) {
        error = "midiChannel must be 1-16";
        return false;
    }
    int activeLevel = root["switchActiveLevel"] | 0;
    if (activeLevel != 0 && activeLevel != 1) {
        error = "switchActiveLevel must be 0 or 1";
        return false;
    }

    JsonObjectConst mappings = root["mappings"];
    JsonArrayConst scenes = root["scenes"];
    if (mappings.isNull() || scenes.isNull() || scenes.size() == 0 || scenes.size() > MAX_SCENES) {
        error = "mappings and 1-16 scenes are required";
        return false;
    }

    for (int i = 0; i < GESTURE_COUNT; i++) {
        JsonVariantConst mappedScene = mappings[GESTURES[i]];
        if (mappedScene.isNull()) {
            error = String("missing mapping ") + GESTURES[i];
            return false;
        }
        if (!validateMapping(mappedScene, GESTURES[i], static_cast<int>(scenes.size()), error)) {
            return false;
        }
    }

    if (!validateBleConfig(root["ble"], static_cast<int>(scenes.size()), error)) {
        return false;
    }

    for (int sceneIndex = 0; sceneIndex < static_cast<int>(scenes.size()); sceneIndex++) {
        JsonObjectConst scene = scenes[sceneIndex];
        const char *name = scene["name"] | "";
        JsonArrayConst steps = scene["steps"];
        if (strlen(name) == 0 || strlen(name) > 31 || steps.isNull() || steps.size() == 0 || steps.size() > MAX_STEPS) {
            error = String("invalid scene ") + sceneIndex;
            return false;
        }
        for (int stepIndex = 0; stepIndex < static_cast<int>(steps.size()); stepIndex++) {
            JsonObjectConst step = steps[stepIndex];
            int cc = step["cc"] | -1;
            int value = step["value"] | -1;
            int delayMs = step["delayMs"] | -1;
            if (!isAllowedCc(cc) || value < 0 || value > 127 || delayMs < 0 || delayMs > 5000) {
                error = String("invalid step in scene ") + sceneIndex;
                return false;
            }
        }
    }

    return true;
}

struct SceneStepData {
    int cc = 0;
    int value = 0;
    int delayMs = 0;
};

void addSceneStep(JsonArray steps, const SceneStepData &data)
{
    JsonObject step = steps.add<JsonObject>();
    step["cc"] = data.cc;
    step["value"] = constrain(data.value, 0, 127);
    step["delayMs"] = normalizedDelayForCc(data.cc, data.delayMs);
}

void normalizeSceneSteps(JsonArray steps)
{
    if (steps.isNull()) {
        return;
    }
    SceneStepData copied[MAX_STEPS];
    int count = 0;
    for (JsonObject step : steps) {
        if (count >= MAX_STEPS) {
            break;
        }
        copied[count].cc = step["cc"] | 0;
        copied[count].value = step["value"] | 0;
        copied[count].delayMs = step["delayMs"] | 0;
        count++;
    }

    steps.clear();
    for (int targetCc = 14; targetCc <= 15; targetCc++) {
        for (int i = 0; i < count; i++) {
            if (copied[i].cc == targetCc) {
                addSceneStep(steps, copied[i]);
            }
        }
    }
    for (int i = 0; i < count; i++) {
        if (!isAlgorithmCc(copied[i].cc)) {
            addSceneStep(steps, copied[i]);
        }
    }
}

void normalizeAllScenes()
{
    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    for (JsonObject scene : scenes) {
        normalizeSceneSteps(scene["steps"].as<JsonArray>());
    }
}

bool loadConfigFromJson(const String &json)
{
    JsonDocument candidate;
    DeserializationError parseError = deserializeJson(candidate, json);
    if (parseError) {
        lastError = String("config parse: ") + parseError.c_str();
        return false;
    }

    String validationError;
    if (!validateConfig(candidate.as<JsonVariantConst>(), validationError)) {
        lastError = validationError;
        return false;
    }

    configDoc.clear();
    configDoc.set(candidate);
    normalizeAllScenes();
    lastError = "";
    return true;
}

void loadConfig()
{
    prefs.begin("delverb", false);
    String saved = prefs.getString("config", "");
    if (saved.length() > 0 && loadConfigFromJson(saved)) {
        persistConfig();
        return;
    }
    loadConfigFromJson(String(FPSTR(DEFAULT_CONFIG_JSON)));
    String compact;
    serializeJson(configDoc, compact);
    prefs.putString("config", compact);
}

void persistConfig()
{
    String compact;
    serializeJson(configDoc, compact);
    prefs.putString("config", compact);
}

uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return ((r & 0xF8) << 8) | ((g & 0xF8) << 3) | (b >> 3);
}

#if DELVERB_ENABLE_DISPLAY
const uint8_t *glyphRows(char c)
{
    static const uint8_t space[7] = {0, 0, 0, 0, 0, 0, 0};
    static const uint8_t colon[7] = {0, 4, 4, 0, 4, 4, 0};
    static const uint8_t dash[7] = {0, 0, 0, 31, 0, 0, 0};
    static const uint8_t dot[7] = {0, 0, 0, 0, 0, 12, 12};
    static const uint8_t slash[7] = {1, 1, 2, 4, 8, 16, 16};
    static const uint8_t nums[10][7] = {
        {31, 17, 19, 21, 25, 17, 31},
        {4, 12, 4, 4, 4, 4, 14},
        {31, 1, 1, 31, 16, 16, 31},
        {31, 1, 1, 15, 1, 1, 31},
        {17, 17, 17, 31, 1, 1, 1},
        {31, 16, 16, 31, 1, 1, 31},
        {31, 16, 16, 31, 17, 17, 31},
        {31, 1, 2, 4, 8, 8, 8},
        {31, 17, 17, 31, 17, 17, 31},
        {31, 17, 17, 31, 1, 1, 31},
    };
    static const uint8_t letters[26][7] = {
        {14, 17, 17, 31, 17, 17, 17},
        {30, 17, 17, 30, 17, 17, 30},
        {31, 16, 16, 16, 16, 16, 31},
        {30, 17, 17, 17, 17, 17, 30},
        {31, 16, 16, 30, 16, 16, 31},
        {31, 16, 16, 30, 16, 16, 16},
        {31, 16, 16, 23, 17, 17, 31},
        {17, 17, 17, 31, 17, 17, 17},
        {31, 4, 4, 4, 4, 4, 31},
        {1, 1, 1, 1, 17, 17, 31},
        {17, 18, 20, 24, 20, 18, 17},
        {16, 16, 16, 16, 16, 16, 31},
        {17, 27, 21, 21, 17, 17, 17},
        {17, 25, 21, 19, 17, 17, 17},
        {31, 17, 17, 17, 17, 17, 31},
        {30, 17, 17, 30, 16, 16, 16},
        {31, 17, 17, 17, 21, 18, 29},
        {30, 17, 17, 30, 20, 18, 17},
        {31, 16, 16, 31, 1, 1, 31},
        {31, 4, 4, 4, 4, 4, 4},
        {17, 17, 17, 17, 17, 17, 31},
        {17, 17, 17, 17, 10, 10, 4},
        {17, 17, 17, 21, 21, 27, 17},
        {17, 10, 4, 4, 4, 10, 17},
        {17, 17, 10, 4, 4, 4, 4},
        {31, 1, 2, 4, 8, 16, 31},
    };

    if (c >= 'a' && c <= 'z') {
        c -= 32;
    }
    if (c >= '0' && c <= '9') {
        return nums[c - '0'];
    }
    if (c >= 'A' && c <= 'Z') {
        return letters[c - 'A'];
    }
    switch (c) {
    case ':':
        return colon;
    case '-':
    case '_':
        return dash;
    case '.':
        return dot;
    case '/':
        return slash;
    default:
        return space;
    }
}

void fillRect(int x, int y, int w, int h, uint16_t color)
{
    if (safeBuffer == nullptr) {
        return;
    }
    int x0 = max(0, x);
    int y0 = max(0, y);
    int x1 = min(SAFE_W, x + w);
    int y1 = min(SAFE_H, y + h);
    for (int py = y0; py < y1; py++) {
        uint16_t *row = safeBuffer + py * SAFE_W;
        for (int px = x0; px < x1; px++) {
            row[px] = color;
        }
    }
}

void drawText(int x, int y, const String &text, uint16_t color, int scale = 4)
{
    int cursor = x;
    for (size_t i = 0; i < text.length(); i++) {
        const uint8_t *rows = glyphRows(text[i]);
        for (int gy = 0; gy < 7; gy++) {
            for (int gx = 0; gx < 5; gx++) {
                if (rows[gy] & (1 << (4 - gx))) {
                    fillRect(cursor + gx * scale, y + gy * scale, scale, scale, color);
                }
            }
        }
        cursor += 6 * scale;
    }
}

int drawTextWidth(const String &text, int scale)
{
    return text.length() * 6 * scale;
}

void drawCenteredText(int centerX, int y, const String &text, uint16_t color, int scale = 4)
{
    drawText(centerX - drawTextWidth(text, scale) / 2, y, text, color, scale);
}

void drawCenteredTextFit(int centerX, int y, const String &text, uint16_t color, int preferredScale, int maxWidth, int minScale = 2)
{
    int scale = preferredScale;
    while (scale > minScale && drawTextWidth(text, scale) > maxWidth) {
        scale--;
    }
    drawCenteredText(centerX, y, text, color, scale);
}

void drawTextBold(int x, int y, const String &text, uint16_t color, int scale = 4)
{
    drawText(x, y, text, color, scale);
    drawText(x + max(1, scale / 2), y, text, color, scale);
}

void drawCenteredTextBold(int centerX, int y, const String &text, uint16_t color, int scale = 4)
{
    int x = centerX - drawTextWidth(text, scale) / 2;
    drawTextBold(x, y, text, color, scale);
}

void drawCenteredTextBoldFit(int centerX, int y, const String &text, uint16_t color, int preferredScale, int maxWidth, int minScale = 2)
{
    int scale = preferredScale;
    while (scale > minScale && drawTextWidth(text, scale) > maxWidth) {
        scale--;
    }
    drawCenteredTextBold(centerX, y, text, color, scale);
}

void setPixel(int x, int y, uint16_t color)
{
    if (safeBuffer == nullptr || x < 0 || y < 0 || x >= SAFE_W || y >= SAFE_H) {
        return;
    }
    safeBuffer[y * SAFE_W + x] = color;
}

void fillCircle(int cx, int cy, int r, uint16_t color)
{
    int rr = r * r;
    for (int y = -r; y <= r; y++) {
        for (int x = -r; x <= r; x++) {
            if (x * x + y * y <= rr) {
                setPixel(cx + x, cy + y, color);
            }
        }
    }
}

void drawRingArc(int cx, int cy, int radius, int thickness, float startDeg, float endDeg, uint16_t color)
{
    if (endDeg < startDeg) {
        return;
    }
    for (float deg = startDeg; deg <= endDeg; deg += 1.5f) {
        float rad = deg * PI / 180.0f;
        float c = cosf(rad);
        float s = sinf(rad);
        for (int t = 0; t < thickness; t++) {
            int rr = radius - t;
            setPixel(cx + static_cast<int>(roundf(c * rr)), cy + static_cast<int>(roundf(s * rr)), color);
        }
    }
}

void drawRadialMark(int cx, int cy, int radius, float deg, uint16_t color)
{
    float rad = deg * PI / 180.0f;
    float c = cosf(rad);
    float s = sinf(rad);
    for (int rr = 8; rr < radius - 8; rr++) {
        fillCircle(cx + static_cast<int>(roundf(c * rr)), cy + static_cast<int>(roundf(s * rr)), POINTER_MARK_RADIUS, color);
    }
}

int ccValue(int cc)
{
    if (cc < 0 || cc >= 128) {
        return -1;
    }
    if (draftActive && draftCcValues[cc] >= 0) {
        return draftCcValues[cc];
    }
    return lastCcValues[cc];
}

String ccValueText(int cc)
{
    int value = ccValue(cc);
    return value < 0 ? "--" : String(value);
}

float ccRatio(int cc)
{
    int value = ccValue(cc);
    if (value < 0) {
        return 0.0f;
    }
    return constrain(value, 0, 127) / 127.0f;
}

const char *delayAlgorithmName()
{
    switch (ccValue(14)) {
    case 0:
        return "TAPE EP-III";
    case 1:
        return "ANALOG DMM";
    case 2:
        return "PRECISION";
    default:
        return "--";
    }
}

const char *reverbAlgorithmName()
{
    switch (ccValue(15)) {
    case 0:
        return "SPRING 65";
    case 1:
        return "PLATE 140";
    case 2:
        return "HALL 224";
    default:
        return "--";
    }
}

const char *bypassText(int cc)
{
    switch (ccValue(cc)) {
    case 0:
        return "OFF";
    case 1:
        return "ON";
    default:
        return "--";
    }
}

void showSceneToast()
{
    toastSceneName = lastSceneName;
    toastDelayName = delayAlgorithmName();
    toastReverbName = reverbAlgorithmName();
    toastUntil = millis() + SCENE_TOAST_MS;
}

void drawKnob(int cx, int cy, const char *label, int cc, int radius, uint16_t body, uint16_t ringTrack, uint16_t ringValue, uint16_t text)
{
    constexpr float arcStart = 135.0f;
    constexpr float arcSweep = 270.0f;
    float ratio = ccRatio(cc);
    drawRingArc(cx, cy, radius + 9, 8, arcStart, arcStart + arcSweep, ringTrack);
    if (ccValue(cc) >= 0) {
        drawRingArc(cx, cy, radius + 9, 8, arcStart, arcStart + arcSweep * ratio, ringValue);
    }
    fillCircle(cx, cy, radius, body);
    float pointer = arcStart + arcSweep * ratio;
    drawRadialMark(cx, cy, radius, pointer, rgb565(255, 242, 224));
    fillCircle(cx, cy, max(13, radius - 17), rgb565(255, 249, 240));
    drawCenteredTextBold(cx, cy - 11, ccValueText(cc), ringValue, 3);
    drawCenteredTextBoldFit(cx, cy + radius + 15, label, text, 3, 165, 2);
}

const char *ccDisplayName(int cc)
{
    switch (cc) {
    case 22:
        return "MIX";
    case 23:
        return "DELAY";
    case 24:
        return "FEEDBACK";
    case 26:
        return "COLOR";
    case 27:
        return "MOD";
    case 28:
        return "REVERB";
    default:
        return "CC";
    }
}

int sliderValueFromX(int x)
{
    constexpr int sliderLeft = 74;
    constexpr int sliderRight = SAFE_W - 74;
    int clamped = constrain(x, sliderLeft, sliderRight);
    return map(clamped, sliderLeft, sliderRight, 0, 127);
}

int sliderXForValue(int value)
{
    constexpr int sliderLeft = 74;
    constexpr int sliderRight = SAFE_W - 74;
    return map(constrain(value, 0, 127), 0, 127, sliderLeft, sliderRight);
}

void drawHorizontalSlider(int y, int value, uint16_t track, uint16_t fill, uint16_t thumb)
{
    constexpr int sliderLeft = 74;
    constexpr int sliderRight = SAFE_W - 74;
    int thumbX = sliderXForValue(value);
    fillRect(sliderLeft, y - 5, sliderRight - sliderLeft, 10, track);
    fillRect(sliderLeft, y - 5, thumbX - sliderLeft, 10, fill);
    fillCircle(thumbX, y, 18, thumb);
    fillCircle(thumbX, y, 10, fill);
}

bool inSettingsIcon(int x, int y)
{
    return inRect(x, y, SAFE_W - 92, 0, SAFE_W, 84);
}

void drawSettingsIcon(uint16_t red, uint16_t text, uint16_t cream)
{
    int cx = SAFE_W - 42;
    int cy = 36;
    fillCircle(cx, cy, 18, red);
    fillCircle(cx, cy, 12, cream);
    fillRect(cx - 9, cy - 6, 18, 4, text);
    fillRect(cx - 9, cy + 2, 18, 4, text);
    fillCircle(cx - 3, cy - 4, 4, red);
    fillCircle(cx + 5, cy + 4, 4, red);
}

void drawMiniLine(int x0, int y0, int x1, int y1, uint16_t color)
{
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        fillCircle(x0, y0, 1, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void drawBluetoothIcon(uint16_t color, uint16_t cream)
{
    int cx = 42;
    int cy = 36;
    fillCircle(cx, cy, 16, cream);
    drawMiniLine(cx, cy - 13, cx, cy + 13, color);
    drawMiniLine(cx, cy - 13, cx + 10, cy - 4, color);
    drawMiniLine(cx + 10, cy - 4, cx, cy + 4, color);
    drawMiniLine(cx, cy + 4, cx + 10, cy + 13, color);
    drawMiniLine(cx + 10, cy + 13, cx, cy - 4, color);
    drawMiniLine(cx - 10, cy - 8, cx + 6, cy + 7, color);
    drawMiniLine(cx - 10, cy + 8, cx + 6, cy - 7, color);
}

const char *gestureDisplayName(int index)
{
    switch (index) {
    case 0:
        return "D0 S";
    case 1:
        return "D0 D";
    case 2:
        return "D0 L";
    case 3:
        return "D1 S";
    case 4:
        return "D1 D";
    case 5:
        return "D1 L";
    case 6:
        return "BOTH";
    default:
        return "--";
    }
}

int mappingSceneIndex(const char *gesture)
{
    JsonVariant mapping = configDoc["mappings"][gesture];
    if (mapping.is<int>()) {
        return mapping.as<int>();
    }
    if (mapping.is<JsonObject>()) {
        JsonObject obj = mapping.as<JsonObject>();
        const char *action = obj["action"] | "";
        if (strcmp(action, "scene") == 0) {
            return obj["scene"] | -1;
        }
    }
    return -1;
}

void setGestureSceneMapping(const char *gesture, int sceneIndex)
{
    JsonObject mappings = configDoc["mappings"].as<JsonObject>();
    JsonObject mapping = mappings[gesture].to<JsonObject>();
    mapping["action"] = "scene";
    mapping["scene"] = sceneIndex;
}

String mappingSceneLabel(int sceneIndex)
{
    if (sceneIndex < 0) {
        return "-";
    }
    return String("Scene ") + String(sceneIndex + 1) + " - " + sceneNameForIndex(sceneIndex);
}

String mappingDisplayText(int gestureIndex)
{
    if (gestureIndex < 0 || gestureIndex >= GESTURE_COUNT) {
        return "None";
    }
    JsonVariant mapping = configDoc["mappings"][GESTURES[gestureIndex]];
    if (mapping.is<int>()) {
        return mappingSceneLabel(mapping.as<int>());
    }
    if (!mapping.is<JsonObject>()) {
        return "None";
    }

    JsonObject obj = mapping.as<JsonObject>();
    const char *action = obj["action"] | "none";
    if (strcmp(action, "scene") == 0) {
        return mappingSceneLabel(obj["scene"] | -1);
    }
    if (strcmp(action, "previous") == 0) {
        return "Previous Scene";
    }
    if (strcmp(action, "next") == 0) {
        return "Next Scene";
    }
    return "None";
}

void setGestureMappingAction(int gestureIndex, const char *action, int sceneIndex = -1)
{
    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    if (gestureIndex < 0 || gestureIndex >= GESTURE_COUNT || action == nullptr) {
        return;
    }
    if (strcmp(action, "scene") == 0 && (sceneIndex < 0 || sceneIndex >= static_cast<int>(scenes.size()))) {
        return;
    }

    JsonObject mappings = configDoc["mappings"].as<JsonObject>();
    JsonObject mapping = mappings[GESTURES[gestureIndex]].to<JsonObject>();
    mapping["action"] = action;
    if (strcmp(action, "scene") == 0) {
        mapping["scene"] = sceneIndex;
    } else {
        mapping.remove("scene");
    }
    persistConfig();
    lastGesture = String("map ") + gestureDisplayName(gestureIndex);
    lastError = "";
    pickerMode = PickerMode::Settings;
    settingsEditGesture = -1;
    paintStatus(true);
}

void drawSettingsPanel(uint16_t red, uint16_t text, uint16_t cream, uint16_t line)
{
    fillRect(20, 62, SAFE_W - 40, 398, red);
    fillRect(28, 70, SAFE_W - 56, 382, cream);
    drawCenteredTextBold(SAFE_W / 2, 88, "SETTINGS", red, 3);
    drawCenteredTextFit(SAFE_W / 2, 118, "SWITCH MAPPING", text, 2, SAFE_W - 90, 1);

    for (int i = 0; i < GESTURE_COUNT; i++) {
        int top = 138 + i * 40;
        fillRect(44, top - 6, SAFE_W - 88, 34, i % 2 == 0 ? rgb565(224, 246, 242) : rgb565(242, 252, 249));
        drawCenteredText(82, top, gestureDisplayName(i), text, 2);
        fillRect(126, top - 3, SAFE_W - 174, 28, rgb565(255, 249, 240));
        drawCenteredTextFit(305, top, mappingDisplayText(i).substring(0, 20), red, 2, 338, 1);
    }

    fillRect(162, 430, 156, 34, line);
    drawCenteredText(240, 436, "EXIT", cream, 2);
}

void drawMappingPicker(uint16_t red, uint16_t text, uint16_t cream, uint16_t line)
{
    fillRect(20, 54, SAFE_W - 40, 414, red);
    fillRect(28, 62, SAFE_W - 56, 398, cream);
    String title = settingsEditGesture >= 0 ? String(gestureDisplayName(settingsEditGesture)) + " MAP" : "MAPPING";
    drawCenteredTextBoldFit(SAFE_W / 2, 78, title, red, 3, SAFE_W - 80, 2);

    const char *actions[] = {"NONE", "PREV", "NEXT"};
    for (int i = 0; i < 3; i++) {
        int left = 42 + i * 148;
        fillRect(left, 116, 124, 34, line);
        drawCenteredText(left + 62, 123, actions[i], cream, 2);
    }

    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    int current = settingsEditGesture >= 0 ? mappingSceneIndex(GESTURES[settingsEditGesture]) : -1;
    for (int i = 0; i < static_cast<int>(scenes.size()) && i < MAX_SCENES; i++) {
        int col = i / 8;
        int row = i % 8;
        int left = col == 0 ? 44 : SAFE_W / 2 + 8;
        int top = 164 + row * 32;
        int width = SAFE_W / 2 - 54;
        if (i == current) {
            fillRect(left, top - 4, width, 26, rgb565(224, 246, 242));
        }
        String name = scenes[i]["name"] | "Scene";
        drawCenteredTextFit(left + width / 2, top, name.substring(0, 14), i == current ? red : text, 2, width - 8, 1);
    }

    fillRect(162, 428, 156, 34, line);
    drawCenteredText(240, 434, "BACK", cream, 2);
}

void drawKnobEditorPopup(uint16_t red, uint16_t brown, uint16_t ringTrack, uint16_t text, uint16_t cream)
{
    if (editPopupCc < 0) {
        return;
    }
    fillRect(26, 76, SAFE_W - 52, 310, red);
    fillRect(34, 84, SAFE_W - 68, 294, cream);
    drawCenteredTextBoldFit(SAFE_W / 2, 102, ccDisplayName(editPopupCc), text, 4, SAFE_W - 96, 2);
    drawKnob(SAFE_W / 2, 196, ccDisplayName(editPopupCc), editPopupCc, 62, brown, ringTrack, red, text);
    drawHorizontalSlider(330, max(0, ccValue(editPopupCc)), ringTrack, red, brown);
}

void drawScenePicker(uint16_t red, uint16_t text, uint16_t cream)
{
    fillRect(26, 72, SAFE_W - 52, 340, red);
    fillRect(34, 80, SAFE_W - 68, 324, cream);
    drawCenteredTextBold(SAFE_W / 2, 98, "SCENES", red, 3);
    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    for (int i = 0; i < static_cast<int>(scenes.size()) && i < MAX_SCENES; i++) {
        int col = i / 8;
        int row = i % 8;
        int left = col == 0 ? 44 : SAFE_W / 2 + 8;
        int top = 138 + row * 36;
        int width = SAFE_W / 2 - 54;
        if (i == lastSceneIndex) {
            fillRect(left, top - 5, width, 28, rgb565(224, 246, 242));
        }
        String name = scenes[i]["name"] | "Scene";
        drawCenteredTextFit(left + width / 2, top, name.substring(0, 13), i == lastSceneIndex ? red : text, 2, width - 8, 1);
    }
}

void drawAdjacentSceneFooter(uint16_t text, uint16_t cream, uint16_t line)
{
    fillRect(28, 444, SAFE_W - 56, 30, cream);
    fillRect(SAFE_W / 2 - 1, 448, 2, 22, line);
    drawCenteredTextBoldFit(138, 450, previousSceneHint().substring(0, 16), text, 2, 220, 1);
    drawCenteredTextBoldFit(362, 450, nextSceneHint().substring(0, 16), text, 2, 220, 1);
}

void paintStatus(bool force = false)
{
    if (!displayReady || lcd == nullptr || safeBuffer == nullptr) {
        return;
    }
    uint32_t now = millis();
    if (!force && (now - lastStatusPaint) < 500) {
        return;
    }
    lastStatusPaint = now;

    const uint16_t bg = rgb565(169, 230, 228);
    const uint16_t inset = rgb565(188, 244, 241);
    const uint16_t edge = rgb565(96, 178, 174);
    const uint16_t text = rgb565(24, 68, 132);
    const uint16_t red = rgb565(235, 0, 24);
    const uint16_t brown = rgb565(169, 101, 56);
    const uint16_t ringTrack = rgb565(72, 126, 122);
    const uint16_t ringValue = red;
    const uint16_t warn = rgb565(170, 0, 18);
    const uint16_t cream = rgb565(255, 249, 240);
    const uint16_t blue = rgb565(0, 88, 255);

    for (int i = 0; i < SAFE_W * SAFE_H; i++) {
        safeBuffer[i] = bg;
    }
    fillRect(8, 8, SAFE_W - 16, SAFE_H - 16, edge);
    fillRect(16, 16, SAFE_W - 32, SAFE_H - 32, inset);

    drawCenteredTextBoldFit(SAFE_W / 2, 25, lastSceneName.substring(0, 20), red, 4, SAFE_W - 50, 2);
    drawBluetoothIcon(bleMidiConnected ? blue : ringTrack, cream);
    drawSettingsIcon(red, text, cream);

    drawKnob(82, 112, "DELAY", 23, 43, brown, ringTrack, ringValue, text);
    drawKnob(240, 112, "FEEDBACK", 24, 43, brown, ringTrack, ringValue, text);
    drawKnob(398, 112, "MIX", 22, 43, brown, ringTrack, ringValue, text);

    drawCenteredTextFit(118, 196, delayAlgorithmName(), red, 4, 214, 2);
    drawCenteredTextFit(360, 196, reverbAlgorithmName(), red, 4, 214, 2);

    drawKnob(82, 286, "COLOR", 26, 43, brown, ringTrack, ringValue, text);
    drawKnob(240, 286, "MOD", 27, 43, brown, ringTrack, ringValue, text);
    drawKnob(398, 286, "REVERB", 28, 43, brown, ringTrack, ringValue, text);

    drawCenteredText(78, 388, String("DLY ") + bypassText(19), text, 2);
    drawCenteredText(402, 388, String("REV ") + bypassText(20), text, 2);
    drawCenteredTextFit(SAFE_W / 2, 384, lastGesture.substring(0, 14), warn, 2, 190, 1);

    if (draftActive) {
        fillRect(46, 414, 156, 44, draftDirty ? red : ringTrack);
        fillRect(278, 414, 156, 44, warn);
        drawCenteredText(124, 424, "SAVE", cream, 3);
        drawCenteredText(356, 424, "CANCEL", cream, 3);
    } else {
        drawAdjacentSceneFooter(text, cream, ringTrack);
    }

    if (pickerMode == PickerMode::Settings) {
        drawSettingsPanel(red, text, cream, ringTrack);
    } else if (pickerMode == PickerMode::SettingsMap) {
        drawMappingPicker(red, text, cream, ringTrack);
    } else if (pickerMode == PickerMode::Scene) {
        drawScenePicker(red, text, cream);
    } else if (pickerMode != PickerMode::None) {
        fillRect(42, 176, SAFE_W - 84, 176, rgb565(248, 252, 247));
        fillRect(48, 182, SAFE_W - 96, 164, rgb565(255, 249, 240));
        bool delayPicker = pickerMode == PickerMode::Delay;
        drawCenteredText(SAFE_W / 2, 196, delayPicker ? "DELAY TYPE" : "REVERB TYPE", red, 3);
        const char *a = delayPicker ? "TAPE EP-III" : "SPRING 65";
        const char *b = delayPicker ? "ANALOG DMM" : "PLATE 140";
        const char *c = delayPicker ? "PRECISION" : "HALL 224";
        int selected = ccValue(delayPicker ? 14 : 15);
        const char *names[3] = {a, b, c};
        for (int i = 0; i < 3; i++) {
            int y = 226 + i * 34;
            if (selected == i) {
                fillRect(84, y - 5, SAFE_W - 168, 28, rgb565(224, 246, 242));
            }
            drawCenteredText(SAFE_W / 2, y, names[i], selected == i ? red : text, 2);
        }
    }

    if (pickerMode != PickerMode::Settings && pickerMode != PickerMode::SettingsMap) {
        drawKnobEditorPopup(red, brown, ringTrack, text, cream);
    }

    if (millis() < toastUntil) {
        fillRect(30, 142, SAFE_W - 60, 156, red);
        fillRect(38, 150, SAFE_W - 76, 140, cream);
        drawCenteredTextFit(SAFE_W / 2, 172, toastSceneName.substring(0, 20), red, 5, SAFE_W - 100, 3);
        drawCenteredTextFit(SAFE_W / 2, 232, String(toastDelayName) + " / " + toastReverbName, text, 3, SAFE_W - 100, 2);
    }

    if (lastError.length() > 0) {
        fillRect(24, 414, SAFE_W - 48, 24, rgb565(255, 214, 196));
        drawCenteredTextFit(SAFE_W / 2, 417, lastError.substring(0, 24), warn, 2, SAFE_W - 70, 1);
    }

    lcd->drawBitmap(SAFE_X, 0, SAFE_W, SAFE_H, reinterpret_cast<const uint8_t *>(safeBuffer), -1);
}

void initDisplay()
{
    panelBoard = new esp_panel::board::Board();
    if (panelBoard == nullptr || !panelBoard->begin()) {
        lastError = "display init failed";
        return;
    }
    lcd = panelBoard->getLCD();
    if (lcd == nullptr) {
        lastError = "lcd unavailable";
        return;
    }
    touch = panelBoard->getTouch();
    auto backlight = panelBoard->getBacklight();
    if (backlight != nullptr) {
        backlight->on();
    }
    safeBuffer = static_cast<uint16_t *>(
        heap_caps_malloc(SAFE_W * SAFE_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
    );
    if (safeBuffer == nullptr) {
        safeBuffer = static_cast<uint16_t *>(heap_caps_malloc(SAFE_W * SAFE_H * sizeof(uint16_t), MALLOC_CAP_8BIT));
    }
    if (safeBuffer == nullptr) {
        lastError = "display buffer alloc failed";
        return;
    }
    displayReady = true;
    paintStatus(true);
}
#else
void paintStatus(bool = false) {}
void initDisplay() {}
void showSceneToast() {}
#endif

struct DebouncedInput {
    bool stable = false;
    uint32_t inactiveSince = 0;

    bool update(bool rawValue, bool &changed)
    {
        uint32_t now = millis();
        changed = false;

        if (rawValue) {
            inactiveSince = 0;
            if (!stable) {
                stable = true;
                changed = true;
            }
            return stable;
        }

        if (!stable) {
            inactiveSince = 0;
            return stable;
        }

        if (inactiveSince == 0) {
            inactiveSince = now;
            return stable;
        }

        if ((now - inactiveSince) >= DEBOUNCE_MS) {
            stable = false;
            inactiveSince = 0;
            changed = true;
        }
        return stable;
    }

    void reset(bool active = false)
    {
        stable = active;
        inactiveSince = 0;
    }
};

struct GestureInput {
    const char *name;
    const char *singleGesture;
    const char *doubleGesture;
    const char *longGesture;
    DebouncedInput input;
    bool pressed = false;
    bool longSent = false;
    uint8_t clickCount = 0;
    uint32_t downAt = 0;
    uint32_t lastUpAt = 0;

    void reset()
    {
        pressed = false;
        longSent = false;
        clickCount = 0;
        downAt = 0;
        lastUpAt = 0;
    }

    void resetAll(bool active = false)
    {
        input.reset(active);
        reset();
    }
};

GestureInput di0 = {"di0", "di0_single", "di0_double", "di0_long"};
GestureInput di1 = {"di1", "di1_single", "di1_double", "di1_long"};
bool bothActive = false;
uint32_t firstDownAt = 0;

String sceneNameForIndex(int sceneIndex)
{
    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    if (sceneIndex < 0 || sceneIndex >= static_cast<int>(scenes.size())) {
        return "-";
    }
    return scenes[sceneIndex]["name"] | "Scene";
}

String adjacentSceneName(int sceneIndex)
{
    return sceneNameForIndex(sceneIndex);
}

String previousSceneHint()
{
    if (sceneHistoryCursor <= 0) {
        return "-";
    }
    return sceneNameForIndex(sceneHistory[sceneHistoryCursor - 1]);
}

String nextSceneHint()
{
    if (sceneHistoryCursor < 0 || sceneHistoryCursor >= static_cast<int8_t>(sceneHistoryCount - 1)) {
        return "-";
    }
    return sceneNameForIndex(sceneHistory[sceneHistoryCursor + 1]);
}

#if DELVERB_ENABLE_DISPLAY
bool touchWasDown = false;
int touchStartX = 0;
int touchStartY = 0;
int touchLastX = 0;
int touchLastY = 0;
int touchActiveCc = -1;
int touchDeltaRemainder = 0;
uint32_t lastTouchTapAt = 0;
uint32_t touchStartAt = 0;
uint32_t touchReleaseStartedAt = 0;
bool settingsHoldCandidate = false;
bool settingsOpenedDuringHold = false;
#endif

struct InputLogEntry {
    uint32_t t = 0;
    char type[12] = "";
    char label[20] = "";
    bool raw0 = false;
    bool raw1 = false;
    bool active0 = false;
    bool active1 = false;
    bool pressed0 = false;
    bool pressed1 = false;
    uint8_t clicks0 = 0;
    uint8_t clicks1 = 0;
    bool both = false;
};

InputLogEntry inputLog[INPUT_LOG_CAPACITY];
uint8_t inputLogHead = 0;
uint8_t inputLogCount = 0;
bool lastRawD0 = false;
bool lastRawD1 = false;
bool rawSnapshotReady = false;

void copyText(char *dest, size_t destSize, const char *value)
{
    if (destSize == 0) {
        return;
    }
    snprintf(dest, destSize, "%s", value == nullptr ? "" : value);
}

void appendInputLog(const char *type, const char *label, bool raw0, bool raw1)
{
    InputLogEntry &entry = inputLog[inputLogHead];
    entry.t = millis();
    copyText(entry.type, sizeof(entry.type), type);
    copyText(entry.label, sizeof(entry.label), label);
    entry.raw0 = raw0;
    entry.raw1 = raw1;
    entry.active0 = di0.input.stable;
    entry.active1 = di1.input.stable;
    entry.pressed0 = di0.pressed;
    entry.pressed1 = di1.pressed;
    entry.clicks0 = di0.clickCount;
    entry.clicks1 = di1.clickCount;
    entry.both = bothActive;

    inputLogHead = (inputLogHead + 1) % INPUT_LOG_CAPACITY;
    if (inputLogCount < INPUT_LOG_CAPACITY) {
        inputLogCount++;
    }
}

void clearInputLog()
{
    inputLogHead = 0;
    inputLogCount = 0;
}

int sceneCount()
{
    return configDoc["scenes"].as<JsonArray>().size();
}

int midiChannel()
{
    return configDoc["midiChannel"] | 2;
}

int switchActiveLevel()
{
    return configDoc["switchActiveLevel"] | 0;
}

void sendCc(int cc, int value)
{
    midiHandler.sendControlChange(midiChannel(), cc, value);
    if (cc >= 0 && cc < 128) {
        lastCcValues[cc] = value;
    }
    Serial.printf("CC ch=%d cc=%d value=%d\n", midiChannel(), cc, value);
}

int sceneStepValue(int sceneIndex, int cc)
{
    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    if (sceneIndex < 0 || sceneIndex >= static_cast<int>(scenes.size())) {
        return -1;
    }
    JsonArray steps = scenes[sceneIndex]["steps"].as<JsonArray>();
    for (JsonObject step : steps) {
        if ((step["cc"] | -1) == cc) {
            return step["value"] | -1;
        }
    }
    return -1;
}

void setSceneStepValue(int sceneIndex, int cc, int value)
{
    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    if (sceneIndex < 0 || sceneIndex >= static_cast<int>(scenes.size())) {
        return;
    }
    JsonArray steps = scenes[sceneIndex]["steps"].as<JsonArray>();
    bool updated = false;
    for (JsonObject step : steps) {
        if ((step["cc"] | -1) == cc) {
            step["value"] = constrain(value, 0, 127);
            step["delayMs"] = normalizedDelayForCc(cc, step["delayMs"] | 0);
            updated = true;
            break;
        }
    }
    if (!updated && steps.size() < MAX_STEPS) {
        JsonObject step = steps.add<JsonObject>();
        step["cc"] = cc;
        step["value"] = constrain(value, 0, 127);
        step["delayMs"] = normalizedDelayForCc(cc, 0);
    }
    normalizeSceneSteps(steps);
}

void clearDraft()
{
    draftActive = false;
    draftDirty = false;
    draftSceneIndex = -1;
    pickerMode = PickerMode::None;
    for (int i = 0; i < 128; i++) {
        draftCcValues[i] = -1;
    }
#if DELVERB_ENABLE_DISPLAY
    touchActiveCc = -1;
    touchDeltaRemainder = 0;
    editPopupCc = -1;
    sliderDragging = false;
    settingsEditGesture = -1;
#endif
}

bool beginDraftForLastScene()
{
    if (lastSceneIndex < 0) {
        lastError = "run a scene first";
        paintStatus(true);
        return false;
    }
    if (draftActive && draftSceneIndex == lastSceneIndex) {
        return true;
    }
    clearDraft();
    draftActive = true;
    draftSceneIndex = lastSceneIndex;
    for (int i = 0; i < EDITABLE_CC_COUNT; i++) {
        int cc = EDITABLE_CCS[i];
        draftCcValues[cc] = sceneStepValue(lastSceneIndex, cc);
    }
    lastError = "";
    return true;
}

void setDraftCcValue(int cc, int value, bool sendLive)
{
    if (cc < 0 || cc >= 128 || !isEditableCc(cc) || !beginDraftForLastScene()) {
        return;
    }
    int clamped = constrain(value, 0, 127);
    if (cc == 14 || cc == 15) {
        clamped = constrain(clamped, 0, 2);
    }
    if (draftCcValues[cc] == clamped) {
        return;
    }
    draftCcValues[cc] = clamped;
    draftDirty = true;
    lastGesture = "touch_edit";
    if (sendLive) {
        sendCc(cc, clamped);
    }
    paintStatus(true);
}

void saveDraftToScene()
{
    if (!draftActive || draftSceneIndex < 0) {
        return;
    }
    for (int i = 0; i < EDITABLE_CC_COUNT; i++) {
        int cc = EDITABLE_CCS[i];
        if (draftCcValues[cc] >= 0) {
            setSceneStepValue(draftSceneIndex, cc, draftCcValues[cc]);
        }
    }
    persistConfig();
    clearDraft();
    lastGesture = "touch_save";
    lastError = "";
    paintStatus(true);
}

void discardDraft()
{
    if (!draftActive) {
        return;
    }
    clearDraft();
    paintStatus(true);
}

void recordSceneHistory(int sceneIndex)
{
    if (sceneHistoryCursor >= 0 && sceneHistory[sceneHistoryCursor] == sceneIndex) {
        return;
    }
    if (sceneHistoryCursor >= 0 && sceneHistoryCursor < static_cast<int8_t>(sceneHistoryCount - 1)) {
        sceneHistoryCount = sceneHistoryCursor + 1;
    }
    if (sceneHistoryCount < SCENE_HISTORY_CAPACITY) {
        sceneHistory[sceneHistoryCount] = sceneIndex;
        sceneHistoryCount++;
        sceneHistoryCursor = sceneHistoryCount - 1;
        return;
    }
    for (int i = 1; i < SCENE_HISTORY_CAPACITY; i++) {
        sceneHistory[i - 1] = sceneHistory[i];
    }
    sceneHistory[SCENE_HISTORY_CAPACITY - 1] = sceneIndex;
    sceneHistoryCursor = SCENE_HISTORY_CAPACITY - 1;
}

bool runSceneInternal(int sceneIndex, const char *source, bool recordHistory)
{
    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    if (sceneIndex < 0 || sceneIndex >= static_cast<int>(scenes.size())) {
        lastError = "scene index out of range";
        paintStatus(true);
        return false;
    }

    if (draftActive) {
        discardDraft();
    }

    JsonObject scene = scenes[sceneIndex].as<JsonObject>();
    lastSceneIndex = sceneIndex;
    lastSceneName = scene["name"] | "Scene";
    lastGesture = source == nullptr ? "-" : source;
    lastError = "";
    if (recordHistory) {
        recordSceneHistory(sceneIndex);
    }

    JsonArray steps = scene["steps"].as<JsonArray>();
    normalizeSceneSteps(steps);
    for (JsonObject step : steps) {
        sendCc(step["cc"] | 0, step["value"] | 0);
        int waitMs = step["delayMs"] | 0;
        if (waitMs > 0) {
            delay(waitMs);
        }
        midiHandler.task();
    }
    if (isSwitchGestureSource(source)) {
        showSceneToast();
    }
    paintStatus(true);
    return true;
}

void cancelDraftAndResendOriginal()
{
    if (!draftActive || draftSceneIndex < 0) {
        return;
    }
    int sceneIndex = draftSceneIndex;
    clearDraft();
    runSceneInternal(sceneIndex, "touch_cancel", false);
}

bool runScene(int sceneIndex, const char *source)
{
    return runSceneInternal(sceneIndex, source, true);
}

bool runPreviousScene(const char *source)
{
    if (sceneHistoryCursor <= 0) {
        lastError = "no previous scene";
        paintStatus(true);
        return false;
    }
    sceneHistoryCursor--;
    return runSceneInternal(sceneHistory[sceneHistoryCursor], source, false);
}

bool runNextScene(const char *source)
{
    if (sceneHistoryCursor < 0 || sceneHistoryCursor >= static_cast<int8_t>(sceneHistoryCount - 1)) {
        lastError = "no next scene";
        paintStatus(true);
        return false;
    }
    sceneHistoryCursor++;
    return runSceneInternal(sceneHistory[sceneHistoryCursor], source, false);
}

bool runGesture(const char *gesture)
{
    appendInputLog("gesture", gesture, lastRawD0, lastRawD1);

    JsonObject mappings = configDoc["mappings"].as<JsonObject>();
    JsonVariant mappedScene = mappings[gesture];
    if (mappedScene.is<int>()) {
        return runScene(mappedScene.as<int>(), gesture);
    }
    if (!mappedScene.is<JsonObject>()) {
        lastError = String("unknown gesture ") + gesture;
        paintStatus(true);
        return false;
    }

    JsonObject mapping = mappedScene.as<JsonObject>();
    const char *action = mapping["action"] | "";
    if (strcmp(action, "none") == 0) {
        lastGesture = gesture;
        lastError = "";
        paintStatus(true);
        return true;
    }
    if (strcmp(action, "previous") == 0) {
        return runPreviousScene(gesture);
    }
    if (strcmp(action, "next") == 0) {
        return runNextScene(gesture);
    }
    if (strcmp(action, "scene") == 0) {
        return runScene(mapping["scene"] | -1, gesture);
    }

    lastError = String("unknown mapping action ") + action;
    paintStatus(true);
    return false;
}

bool runBleProgramChange(uint8_t channel, uint8_t program)
{
    char key[4];
    snprintf(key, sizeof(key), "%u", static_cast<unsigned>(program));
    lastGesture = String("BLE PC ") + String(program);
    lastError = "";

    JsonVariant mapped = configDoc["ble"]["pcMappings"][key];
    if (mapped.isNull()) {
        paintStatus(true);
        return true;
    }
    if (mapped.is<int>()) {
        return runScene(mapped.as<int>(), "ble_pc");
    }
    if (!mapped.is<JsonObject>()) {
        lastError = String("bad BLE PC map ") + key;
        paintStatus(true);
        return false;
    }

    JsonObject mapping = mapped.as<JsonObject>();
    const char *action = mapping["action"] | "";
    if (strcmp(action, "none") == 0) {
        paintStatus(true);
        return true;
    }
    if (strcmp(action, "previous") == 0) {
        return runPreviousScene("ble_pc");
    }
    if (strcmp(action, "next") == 0) {
        return runNextScene("ble_pc");
    }
    if (strcmp(action, "scene") == 0) {
        return runScene(mapping["scene"] | -1, "ble_pc");
    }

    lastError = String("bad BLE PC action ") + action;
    paintStatus(true);
    return false;
}

void forwardBleControlChange(uint8_t channel, uint8_t controller, uint8_t value)
{
    midiHandler.sendControlChange(channel, controller, value);
    if (channel == midiChannel() && controller < 128) {
        lastCcValues[controller] = value;
    }
    lastGesture = String("BLE CC ") + String(controller);
    lastError = "";
    paintStatus(true);
}

int bleMidiMessageLength(uint8_t status)
{
    uint8_t type = status & 0xF0;
    if (type == 0xC0 || type == 0xD0) {
        return 2;
    }
    if (type >= 0x80 && type <= 0xE0) {
        return 3;
    }
    return 0;
}

void handleBleMidiMessage(const uint8_t *message, int length)
{
    if (length <= 0) {
        return;
    }
    uint8_t status = message[0];
    uint8_t channel = (status & 0x0F) + 1;
    switch (status & 0xF0) {
    case 0xB0:
        if (length >= 3) {
            forwardBleControlChange(channel, message[1], message[2]);
        }
        break;
    case 0xC0:
        if (length >= 2) {
            runBleProgramChange(channel, message[1]);
        }
        break;
    default:
        break;
    }
}

void processBleMidiPacket(const uint8_t *data, size_t length)
{
    if (data == nullptr || length < 2 || (data[0] & 0x80) == 0) {
        return;
    }

    size_t i = 1;
    uint8_t runningStatus = 0;
    while (i < length) {
        if (data[i] & 0x80) {
            i++;
            if (i >= length) {
                break;
            }
        }

        uint8_t status = data[i];
        if (status & 0x80) {
            runningStatus = status;
            i++;
        } else if (runningStatus != 0) {
            status = runningStatus;
        } else {
            i++;
            continue;
        }

        int messageLength = bleMidiMessageLength(status);
        if (messageLength == 0 || i + static_cast<size_t>(messageLength - 1) > length) {
            break;
        }

        uint8_t message[3] = {status, 0, 0};
        int copied = 1;
        while (copied < messageLength && i < length && (data[i] & 0x80) == 0) {
            message[copied++] = data[i++];
        }
        if (copied == messageLength) {
            handleBleMidiMessage(message, messageLength);
        }
    }
}

#if DELVERB_ENABLE_BLE_MIDI
void onBleMidiNotify(BLERemoteCharacteristic *, uint8_t *data, size_t length, bool)
{
    processBleMidiPacket(data, length);
}

class BleMidiClientCallbacks : public BLEClientCallbacks {
public:
    void onConnect(BLEClient *) override {}

    void onDisconnect(BLEClient *) override
    {
        bleMidiConnected = false;
        bleMidiDeviceName = "-";
        paintStatus(true);
    }
};

class FootCtrlPlusAdvertisedCallbacks : public BLEAdvertisedDeviceCallbacks {
public:
    void onResult(BLEAdvertisedDevice advertisedDevice) override
    {
        if (bleMidiCandidateFound) {
            return;
        }

        String address = advertisedDevice.getAddress().toString();
        if (bleMidiHasStoredDevice) {
            if (!address.equalsIgnoreCase(bleMidiStoredAddress)) {
                return;
            }
        } else {
            const char *targetName = configDoc["ble"]["deviceName"] | BLE_MIDI_TARGET_NAME;
            if (!advertisedDevice.haveName() || advertisedDevice.getName() != targetName) {
                return;
            }
        }

        if (advertisedDevice.haveServiceUUID() && !advertisedDevice.isAdvertisingService(BLEUUID(BLE_MIDI_SERVICE_UUID))) {
            return;
        }

        bleMidiCandidateAddress = address;
        bleMidiCandidateAddressType = advertisedDevice.getAddressType();
        bleMidiDeviceName = advertisedDevice.haveName() ? advertisedDevice.getName() : BLE_MIDI_TARGET_NAME;
        bleMidiCandidateFound = true;
        if (advertisedDevice.getScan() != nullptr) {
            advertisedDevice.getScan()->stop();
        }
    }
};

BleMidiClientCallbacks bleMidiClientCallbacks;
FootCtrlPlusAdvertisedCallbacks footCtrlPlusAdvertisedCallbacks;

bool connectBleMidiCandidate()
{
    if (bleMidiCandidateAddress.length() == 0) {
        return false;
    }
    if (bleMidiClient == nullptr) {
        bleMidiClient = BLEDevice::createClient();
        bleMidiClient->setClientCallbacks(&bleMidiClientCallbacks);
    } else if (bleMidiClient->isConnected()) {
        bleMidiClient->disconnect();
    }

    if (!bleMidiClient->connect(BLEAddress(bleMidiCandidateAddress), bleMidiCandidateAddressType, 7000)) {
        bleMidiConnected = false;
        return false;
    }
    bleMidiClient->setMTU(64);

    BLERemoteService *service = bleMidiClient->getService(BLEUUID(BLE_MIDI_SERVICE_UUID));
    if (service == nullptr) {
        bleMidiClient->disconnect();
        return false;
    }
    BLERemoteCharacteristic *characteristic = service->getCharacteristic(BLEUUID(BLE_MIDI_CHARACTERISTIC_UUID));
    if (characteristic == nullptr || !characteristic->canNotify()) {
        bleMidiClient->disconnect();
        return false;
    }

    characteristic->registerForNotify(onBleMidiNotify, true);
    bleMidiConnected = true;
    bleMidiConnectedAddress = bleMidiCandidateAddress;
    if (!bleMidiHasStoredDevice) {
        prefs.putString("bleMidiAddr", bleMidiCandidateAddress);
        bleMidiStoredAddress = bleMidiCandidateAddress;
        bleMidiHasStoredDevice = true;
    }
    lastError = "";
    paintStatus(true);
    return true;
}

void initBleMidi()
{
    bleMidiStoredAddress = prefs.getString("bleMidiAddr", "");
    bleMidiHasStoredDevice = bleMidiStoredAddress.length() > 0;
    BLEDevice::init("DelVerbCtrl");
    BLEDevice::setMTU(64);
    bleMidiReady = true;
}

void pollBleMidi()
{
    if (!bleMidiReady) {
        return;
    }
    if (bleMidiClient != nullptr && bleMidiConnected && !bleMidiClient->isConnected()) {
        bleMidiConnected = false;
        bleMidiDeviceName = "-";
        paintStatus(true);
    }
    if (bleMidiConnected) {
        return;
    }

    uint32_t now = millis();
    if (lastBleScanAt != 0 && (now - lastBleScanAt) < BLE_SCAN_INTERVAL_MS) {
        return;
    }
    lastBleScanAt = now;
    bleMidiCandidateFound = false;
    bleMidiCandidateAddress = "";
    bleMidiScanning = true;

    BLEScan *scan = BLEDevice::getScan();
    scan->setAdvertisedDeviceCallbacks(&footCtrlPlusAdvertisedCallbacks, false);
    scan->setActiveScan(true);
    scan->setInterval(96);
    scan->setWindow(48);
    scan->start(BLE_SCAN_SECONDS, false);
    scan->clearResults();
    bleMidiScanning = false;

    if (bleMidiCandidateFound) {
        connectBleMidiCandidate();
    }
}
#else
void initBleMidi() {}
void pollBleMidi() {}
#endif

void handleGestureInput(GestureInput &gi, bool level)
{
    uint32_t now = millis();
    bool changed = false;
    bool pressed = gi.input.update(level, changed);

    if (changed && pressed) {
        gi.pressed = true;
        gi.longSent = false;
        gi.downAt = now;
        if (firstDownAt == 0) {
            firstDownAt = now;
        }
        appendInputLog("press", gi.name, lastRawD0, lastRawD1);
    }

    if (gi.pressed && !gi.longSent && pressed && (now - gi.downAt) >= LONG_MS && !bothActive) {
        gi.longSent = true;
        gi.clickCount = 0;
        runGesture(gi.longGesture);
    }

    if (changed && !pressed && gi.pressed) {
        gi.pressed = false;
        if (!gi.longSent && !bothActive) {
            gi.clickCount++;
            gi.lastUpAt = now;
        }
        if (!di0.pressed && !di1.pressed) {
            firstDownAt = 0;
        }
        appendInputLog("release", gi.name, lastRawD0, lastRawD1);
    }

    if (gi.clickCount > 0 && (now - gi.lastUpAt) > DOUBLE_MS && !bothActive) {
        const char *gesture = gi.clickCount >= 2 ? gi.doubleGesture : gi.singleGesture;
        gi.clickCount = 0;
        runGesture(gesture);
    }
}

bool readSwitchPin(uint8_t pin)
{
    if (switchExpander == nullptr) {
        return false;
    }
    int level = switchExpander->digitalRead(pin);
    return level == switchActiveLevel();
}

void appendJsonBool(String &out, bool value)
{
    out += value ? "true" : "false";
}

void appendJsonString(String &out, const char *value)
{
    out += '"';
    const char *text = value == nullptr ? "" : value;
    for (size_t i = 0; text[i] != '\0'; i++) {
        char c = text[i];
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            out += c;
            break;
        }
    }
    out += '"';
}

void appendInputLogEntryJson(String &out, const InputLogEntry &entry)
{
    out += "{\"t\":";
    out += entry.t;
    out += ",\"type\":";
    appendJsonString(out, entry.type);
    out += ",\"label\":";
    appendJsonString(out, entry.label);
    out += ",\"raw0\":";
    appendJsonBool(out, entry.raw0);
    out += ",\"raw1\":";
    appendJsonBool(out, entry.raw1);
    out += ",\"active0\":";
    appendJsonBool(out, entry.active0);
    out += ",\"active1\":";
    appendJsonBool(out, entry.active1);
    out += ",\"pressed0\":";
    appendJsonBool(out, entry.pressed0);
    out += ",\"pressed1\":";
    appendJsonBool(out, entry.pressed1);
    out += ",\"clicks0\":";
    out += static_cast<int>(entry.clicks0);
    out += ",\"clicks1\":";
    out += static_cast<int>(entry.clicks1);
    out += ",\"both\":";
    appendJsonBool(out, entry.both);
    out += "}";
}

void appendGestureInputStateJson(String &out, const GestureInput &gi)
{
    out += "{\"active\":";
    appendJsonBool(out, gi.input.stable);
    out += ",\"pressed\":";
    appendJsonBool(out, gi.pressed);
    out += ",\"longSent\":";
    appendJsonBool(out, gi.longSent);
    out += ",\"clicks\":";
    out += static_cast<int>(gi.clickCount);
    out += ",\"downAt\":";
    out += gi.downAt;
    out += ",\"lastUpAt\":";
    out += gi.lastUpAt;
    out += "}";
}

void sendInputLogResponse()
{
    String out;
    out.reserve(192 + static_cast<int>(inputLogCount) * 150);
    out += "{\"now\":";
    out += millis();
    out += ",\"count\":";
    out += static_cast<int>(inputLogCount);
    out += ",\"capacity\":";
    out += static_cast<int>(INPUT_LOG_CAPACITY);
    out += ",\"events\":[";

    uint8_t first = (inputLogHead + INPUT_LOG_CAPACITY - inputLogCount) % INPUT_LOG_CAPACITY;
    for (uint8_t offset = 0; offset < inputLogCount; offset++) {
        if (offset > 0) {
            out += ",";
        }
        appendInputLogEntryJson(out, inputLog[(first + offset) % INPUT_LOG_CAPACITY]);
    }

    out += "]}";
    server.send(200, "application/json", out);
}

void sendInputStateResponse()
{
    bool readRaw0 = inputReady ? readSwitchPin(DI0_PIN) : false;
    bool readRaw1 = inputReady ? readSwitchPin(DI1_PIN) : false;

    String out;
    out.reserve(900);
    out += "{\"now\":";
    out += millis();
    out += ",\"inputReady\":";
    appendJsonBool(out, inputReady);
    out += ",\"midiReady\":";
    appendJsonBool(out, midiReady);
    out += ",\"switchActiveLevel\":";
    out += switchActiveLevel();
    out += ",\"lastRaw\":{\"di0\":";
    appendJsonBool(out, lastRawD0);
    out += ",\"di1\":";
    appendJsonBool(out, lastRawD1);
    out += "},\"readRaw\":{\"di0\":";
    appendJsonBool(out, readRaw0);
    out += ",\"di1\":";
    appendJsonBool(out, readRaw1);
    out += "},\"di0\":";
    appendGestureInputStateJson(out, di0);
    out += ",\"di1\":";
    appendGestureInputStateJson(out, di1);
    out += ",\"bothActive\":";
    appendJsonBool(out, bothActive);
    out += ",\"bleMidi\":{\"ready\":";
    appendJsonBool(out, bleMidiReady);
    out += ",\"connected\":";
    appendJsonBool(out, bleMidiConnected);
    out += ",\"paired\":";
    appendJsonBool(out, bleMidiHasStoredDevice);
    out += ",\"scanning\":";
    appendJsonBool(out, bleMidiScanning);
    out += ",\"deviceName\":";
    appendJsonString(out, bleMidiDeviceName.c_str());
    out += ",\"storedAddress\":";
    appendJsonString(out, bleMidiStoredAddress.c_str());
    out += ",\"connectedAddress\":";
    appendJsonString(out, bleMidiConnectedAddress.c_str());
    out += "}";
    out += ",\"firstDownAt\":";
    out += firstDownAt;
    out += ",\"lastGesture\":";
    appendJsonString(out, lastGesture.c_str());
    out += ",\"lastSceneName\":";
    appendJsonString(out, lastSceneName.c_str());
    out += ",\"lastError\":";
    appendJsonString(out, lastError.c_str());
    out += ",\"logCount\":";
    out += static_cast<int>(inputLogCount);
    out += ",\"timing\":{\"debounceMs\":";
    out += DEBOUNCE_MS;
    out += ",\"doubleMs\":";
    out += DOUBLE_MS;
    out += ",\"longMs\":";
    out += LONG_MS;
    out += ",\"bothWindowMs\":";
    out += BOTH_WINDOW_MS;
    out += "}}";
    server.send(200, "application/json", out);
}

void pollSwitches()
{
    if (!inputReady) {
        return;
    }

    bool d0 = readSwitchPin(DI0_PIN);
    bool d1 = readSwitchPin(DI1_PIN);
    uint32_t now = millis();

    if (!rawSnapshotReady || d0 != lastRawD0 || d1 != lastRawD1) {
        const char *label = "initial";
        if (rawSnapshotReady) {
            if (d0 != lastRawD0 && d1 != lastRawD1) {
                label = "di0+di1";
            } else if (d0 != lastRawD0) {
                label = "di0";
            } else {
                label = "di1";
            }
        }
        lastRawD0 = d0;
        lastRawD1 = d1;
        rawSnapshotReady = true;
        appendInputLog("raw", label, d0, d1);
    }

    if (d0 || d1) {
        if (firstDownAt == 0) {
            firstDownAt = now;
        }
    }
    if (d0 && d1 && !bothActive && (now - firstDownAt) <= BOTH_WINDOW_MS) {
        bothActive = true;
        di0.resetAll(true);
        di1.resetAll(true);
        runGesture("both_press");
    }
    if (bothActive) {
        bool changed0 = false;
        bool changed1 = false;
        di0.input.update(d0, changed0);
        di1.input.update(d1, changed1);
        if (!d0 && !d1) {
            appendInputLog("release", "di0+di1", d0, d1);
            bothActive = false;
            firstDownAt = 0;
            di0.resetAll(false);
            di1.resetAll(false);
        }
        return;
    }

    handleGestureInput(di0, d0);
    handleGestureInput(di1, d1);
}

void initSwitchInputs()
{
#if DELVERB_ENABLE_DISPLAY
    if (panelBoard != nullptr && panelBoard->getIO_Expander() != nullptr) {
        switchExpander = panelBoard->getIO_Expander()->getBase();
    }
#endif
    if (switchExpander == nullptr) {
        ownedExpander = new esp_expander::CH422G(I2C_SCL, I2C_SDA, ESP_IO_EXPANDER_I2C_CH422G_ADDRESS);
        if (ownedExpander == nullptr || !ownedExpander->init() || !ownedExpander->begin()) {
            lastError = "CH422G init failed";
            return;
        }
        switchExpander = ownedExpander;
    }

#if DELVERB_CH422_FORCE_INPUT_MODE
    static_cast<esp_expander::CH422G *>(switchExpander)->enableAllIO_Input();
#endif
    inputReady = true;
}

#if DELVERB_ENABLE_DISPLAY
int distanceSquared(int x1, int y1, int x2, int y2)
{
    int dx = x1 - x2;
    int dy = y1 - y2;
    return dx * dx + dy * dy;
}

int knobCcAt(int x, int y)
{
    struct KnobZone {
        int x;
        int y;
        int cc;
    };
    const KnobZone zones[] = {
        {82, 112, 23},
        {240, 112, 24},
        {398, 112, 22},
        {82, 286, 26},
        {240, 286, 27},
        {398, 286, 28},
    };
    int rr = KNOB_TOUCH_RADIUS * KNOB_TOUCH_RADIUS;
    for (const auto &zone : zones) {
        if (distanceSquared(x, y, zone.x, zone.y) <= rr) {
            return zone.cc;
        }
    }
    return -1;
}

bool inRect(int x, int y, int left, int top, int right, int bottom)
{
    return x >= left && x <= right && y >= top && y <= bottom;
}

void adjustDraftCcValue(int cc, int delta)
{
    int current = ccValue(cc);
    if (current < 0) {
        current = 0;
    }
    setDraftCcValue(cc, current + delta, true);
}

bool inSliderRect(int x, int y)
{
    return editPopupCc >= 0 && inRect(x, y, 54, 298, SAFE_W - 54, 358);
}

void updateSliderFromTouch(int x)
{
    if (editPopupCc < 0) {
        return;
    }
    setDraftCcValue(editPopupCc, sliderValueFromX(x), true);
}

void openKnobEditor(int cc)
{
    if (cc >= 0 && beginDraftForLastScene()) {
        pickerMode = PickerMode::None;
        editPopupCc = cc;
        sliderDragging = false;
        paintStatus(true);
    }
}

bool handleSceneNavigationTap(int x, int y)
{
    if (draftActive || !inRect(x, y, 18, 438, SAFE_W - 18, 478)) {
        return false;
    }
    if (x < SAFE_W / 2) {
        runPreviousScene("touch_prev");
        return true;
    }
    runNextScene("touch_next");
    return true;
}

bool handleSettingsTap(int x, int y)
{
    if (pickerMode != PickerMode::Settings) {
        return false;
    }
    if (inRect(x, y, 150, 424, 330, 470) || inSettingsIcon(x, y)) {
        pickerMode = PickerMode::None;
        settingsEditGesture = -1;
        paintStatus(true);
        return true;
    }
    for (int i = 0; i < GESTURE_COUNT; i++) {
        int top = 138 + i * 40;
        if (inRect(x, y, 42, top - 10, SAFE_W - 42, top + 32)) {
            settingsEditGesture = i;
            pickerMode = PickerMode::SettingsMap;
            paintStatus(true);
            return true;
        }
    }
    return true;
}

void handleMappingPickerTap(int x, int y)
{
    if (settingsEditGesture < 0 || settingsEditGesture >= GESTURE_COUNT) {
        pickerMode = PickerMode::Settings;
        settingsEditGesture = -1;
        paintStatus(true);
        return;
    }
    if (inSettingsIcon(x, y) || inRect(x, y, 150, 422, 330, 470)) {
        pickerMode = PickerMode::Settings;
        settingsEditGesture = -1;
        paintStatus(true);
        return;
    }

    if (inRect(x, y, 42, 110, 166, 154)) {
        setGestureMappingAction(settingsEditGesture, "none");
        return;
    }
    if (inRect(x, y, 190, 110, 314, 154)) {
        setGestureMappingAction(settingsEditGesture, "previous");
        return;
    }
    if (inRect(x, y, 338, 110, 464, 154)) {
        setGestureMappingAction(settingsEditGesture, "next");
        return;
    }

    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    for (int i = 0; i < static_cast<int>(scenes.size()) && i < MAX_SCENES; i++) {
        int col = i / 8;
        int row = i % 8;
        int left = col == 0 ? 44 : SAFE_W / 2 + 8;
        int top = 156 + row * 32;
        int width = SAFE_W / 2 - 54;
        if (inRect(x, y, left, top, left + width, top + 30)) {
            setGestureMappingAction(settingsEditGesture, "scene", i);
            return;
        }
    }
}

void handleScenePickerTap(int x, int y)
{
    JsonArray scenes = configDoc["scenes"].as<JsonArray>();
    for (int i = 0; i < static_cast<int>(scenes.size()) && i < MAX_SCENES; i++) {
        int col = i / 8;
        int row = i % 8;
        int left = col == 0 ? 44 : SAFE_W / 2 + 8;
        int top = 128 + row * 36;
        int width = SAFE_W / 2 - 54;
        if (inRect(x, y, left, top, left + width, top + 34)) {
            pickerMode = PickerMode::None;
            editPopupCc = -1;
            runScene(i, "touch_scene");
            return;
        }
    }
    pickerMode = PickerMode::None;
    paintStatus(true);
}

void handlePickerTap(int x, int y)
{
    if (pickerMode == PickerMode::SettingsMap) {
        handleMappingPickerTap(x, y);
        return;
    }
    if (pickerMode == PickerMode::Scene) {
        handleScenePickerTap(x, y);
        return;
    }
    if (pickerMode == PickerMode::None || pickerMode == PickerMode::Settings) {
        return;
    }
    int cc = pickerMode == PickerMode::Delay ? 14 : 15;
    for (int i = 0; i < 3; i++) {
        int top = 214 + i * 34;
        int bottom = top + 32;
        if (inRect(x, y, 78, top, SAFE_W - 78, bottom)) {
                setDraftCcValue(cc, i, true);
                pickerMode = PickerMode::None;
                editPopupCc = -1;
                paintStatus(true);
                return;
            }
    }
    pickerMode = PickerMode::None;
    paintStatus(true);
}

bool handleDraftButtonTap(int x, int y)
{
    if (!draftActive) {
        return false;
    }
    if (inRect(x, y, 46, 414, 202, 458)) {
        saveDraftToScene();
        return true;
    }
    if (inRect(x, y, 278, 414, 434, 458)) {
        cancelDraftAndResendOriginal();
        return true;
    }
    return false;
}

void handleTouchDown(int x, int y)
{
    touchActiveCc = -1;
    touchDeltaRemainder = 0;
    sliderDragging = false;
    touchStartAt = millis();
    settingsHoldCandidate = inSettingsIcon(x, y) && pickerMode != PickerMode::Settings && pickerMode != PickerMode::SettingsMap;
    settingsOpenedDuringHold = false;
    if (pickerMode == PickerMode::Settings || pickerMode == PickerMode::SettingsMap) {
        return;
    }
    if (inSliderRect(x, y)) {
        sliderDragging = true;
        updateSliderFromTouch(x);
    }
}

void handleTouchMove(int x, int y)
{
    if (settingsHoldCandidate) {
        int totalMove = abs(x - touchStartX) + abs(y - touchStartY);
        if (totalMove > TOUCH_LONG_MOVE_LIMIT) {
            settingsHoldCandidate = false;
        }
    }
    if (sliderDragging) {
        updateSliderFromTouch(x);
    }
}

void handleTouchTap(int x, int y)
{
    if (handleSettingsTap(x, y)) {
        return;
    }
    if (handleDraftButtonTap(x, y)) {
        return;
    }
    if (editPopupCc >= 0) {
        if (inSliderRect(x, y)) {
            updateSliderFromTouch(x);
            return;
        }
        editPopupCc = -1;
        sliderDragging = false;
        paintStatus(true);
        return;
    }
    if (pickerMode != PickerMode::None) {
        handlePickerTap(x, y);
        return;
    }
    if (inSettingsIcon(x, y)) {
        return;
    }
    if (handleSceneNavigationTap(x, y)) {
        return;
    }
    if (inRect(x, y, 22, 12, SAFE_W - 22, 66)) {
        pickerMode = PickerMode::Scene;
        editPopupCc = -1;
        paintStatus(true);
        return;
    }
    if (inRect(x, y, 30, 180, 230, 220) && beginDraftForLastScene()) {
        pickerMode = PickerMode::Delay;
        editPopupCc = -1;
        paintStatus(true);
        return;
    }
    if (inRect(x, y, 250, 180, 470, 220) && beginDraftForLastScene()) {
        pickerMode = PickerMode::Reverb;
        editPopupCc = -1;
        paintStatus(true);
        return;
    }
    openKnobEditor(knobCcAt(x, y));
}

void resetTouchState()
{
    touchWasDown = false;
    touchActiveCc = -1;
    touchDeltaRemainder = 0;
    sliderDragging = false;
    settingsHoldCandidate = false;
    settingsOpenedDuringHold = false;
    touchReleaseStartedAt = 0;
}

void pollTouch()
{
    if (touch == nullptr) {
        return;
    }
    esp_panel::drivers::TouchPoint point;
    int count = touch->readPoints(&point, 1, 0);
    bool down = count > 0;
    uint32_t now = millis();
    if (!down) {
        if (!touchWasDown) {
            touchReleaseStartedAt = 0;
            return;
        }
        if (touchReleaseStartedAt == 0) {
            touchReleaseStartedAt = now;
            return;
        }
        if ((now - touchReleaseStartedAt) < TOUCH_RELEASE_DEBOUNCE_MS) {
            return;
        }
        if (!settingsOpenedDuringHold) {
            int totalMove = abs(touchLastX - touchStartX) + abs(touchLastY - touchStartY);
            if (totalMove <= TOUCH_TAP_MOVE_LIMIT && (lastTouchTapAt == 0 || (now - lastTouchTapAt) >= TOUCH_TAP_COOLDOWN_MS)) {
                lastTouchTapAt = now;
                handleTouchTap(touchLastX, touchLastY);
            }
        }
        resetTouchState();
        return;
    }
    touchReleaseStartedAt = 0;

    int x = point.x - SAFE_X;
    int y = point.y;
    if (x < 0 || x >= SAFE_W || y < 0 || y >= SAFE_H) {
        return;
    }
    if (!touchWasDown) {
        touchWasDown = true;
        touchStartX = x;
        touchStartY = y;
        touchLastX = x;
        touchLastY = y;
        handleTouchDown(x, y);
        return;
    }
    if (settingsHoldCandidate && !settingsOpenedDuringHold && (millis() - touchStartAt) >= SETTINGS_LONG_PRESS_MS) {
        pickerMode = PickerMode::Settings;
        editPopupCc = -1;
        sliderDragging = false;
        settingsEditGesture = -1;
        settingsHoldCandidate = false;
        settingsOpenedDuringHold = true;
        paintStatus(true);
    }
    handleTouchMove(x, y);
    touchLastX = x;
    touchLastY = y;
}
#else
void pollTouch() {}
#endif

void sendConfigResponse()
{
    String out;
    serializeJson(configDoc, out);
    server.send(200, "application/json", out);
}

void setupWebServer()
{
    server.on("/", HTTP_GET, []() {
        server.send_P(200, "text/html; charset=utf-8", WEB_INDEX_HTML);
    });
    server.on("/api/config", HTTP_GET, []() {
        sendConfigResponse();
    });
    server.on("/api/config", HTTP_POST, []() {
        String body = server.arg("plain");
        if (!loadConfigFromJson(body)) {
            server.send(400, "text/plain", lastError);
            paintStatus(true);
            return;
        }
        persistConfig();
        sendConfigResponse();
        paintStatus(true);
    });
    server.on("/api/input-state", HTTP_GET, []() {
        sendInputStateResponse();
    });
    server.on("/api/input-log", HTTP_GET, []() {
        sendInputLogResponse();
    });
    server.on("/api/input-log/clear", HTTP_POST, []() {
        clearInputLog();
        sendInputLogResponse();
    });
    server.on("/api/run", HTTP_POST, []() {
        if (server.hasArg("scene")) {
            int sceneIndex = server.arg("scene").toInt();
            if (!runScene(sceneIndex, "web")) {
                server.send(400, "text/plain", lastError);
                return;
            }
            server.send(200, "text/plain", "ok");
            return;
        }
        if (server.hasArg("gesture")) {
            if (!runGesture(server.arg("gesture").c_str())) {
                server.send(400, "text/plain", lastError);
                return;
            }
            server.send(200, "text/plain", "ok");
            return;
        }
        server.send(400, "text/plain", "scene or gesture is required");
    });
    server.on("/api/factory-reset", HTTP_POST, []() {
        prefs.remove("config");
        loadConfigFromJson(String(FPSTR(DEFAULT_CONFIG_JSON)));
        persistConfig();
        sendConfigResponse();
        paintStatus(true);
    });
    server.onNotFound([]() {
        server.send(404, "text/plain", "not found");
    });
    server.begin();
}

void initMidi()
{
    midiHandler.addTransport(&usbHost);
    midiReady = usbHost.begin();
    midiHandler.begin();
    if (!midiReady) {
        lastError = usbHost.getLastError();
    }
}

} // namespace

void setup()
{
    Serial.begin(115200);
    delay(300);
    Serial.println("DelVerb Ctrl boot");
    for (int i = 0; i < 128; i++) {
        lastCcValues[i] = -1;
        draftCcValues[i] = -1;
    }

    loadConfig();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    setupWebServer();

    initDisplay();
    initSwitchInputs();
    initMidi();
    initBleMidi();

    Serial.print("Web UI: http://");
    Serial.println(WiFi.softAPIP());
    paintStatus(true);
}

void loop()
{
    server.handleClient();
    midiHandler.task();
    pollSwitches();
    pollBleMidi();
    pollTouch();
    paintStatus(false);
    delay(3);
}
