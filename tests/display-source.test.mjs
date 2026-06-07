import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";

const source = readFileSync(new URL("../src/main.cpp", import.meta.url), "utf8");

test("safe area algorithm and recent-action labels omit redundant prefixes", () => {
  assert.doesNotMatch(source, /String\("DELAY "\) \+ delayAlgorithmName/);
  assert.doesNotMatch(source, /String\("REVERB "\) \+ reverbAlgorithmName/);
  assert.doesNotMatch(source, /String\("GEST "\) \+ lastGesture/);
});

test("switch-triggered scene runs show a short scene toast", () => {
  assert.match(source, /SCENE_TOAST_MS = 1000/);
  assert.match(source, /toastUntil = millis\(\) \+ SCENE_TOAST_MS/);
  assert.match(source, /toastSceneName/);
});

test("safe area supports scene picking, history previous-next touch zones, and knob slider editing", () => {
  assert.match(source, /PickerMode::Scene/);
  assert.match(source, /editPopupCc/);
  assert.match(source, /sliderValueFromX/);
  assert.match(source, /sceneHistory\[sceneHistoryCursor - 1\]/);
  assert.match(source, /sceneHistory\[sceneHistoryCursor \+ 1\]/);
  assert.match(source, /runPreviousScene\("touch_prev"\)/);
  assert.match(source, /runNextScene\("touch_next"\)/);
  assert.doesNotMatch(source, /runScene\(lastSceneIndex - 1,\s*"touch_prev"\)/);
  assert.doesNotMatch(source, /lastSceneIndex \+ 1/);
  assert.match(source, /drawAdjacentSceneFooter/);
  assert.doesNotMatch(source, /String\("PREV "\)/);
  assert.doesNotMatch(source, /String\("NEXT "\)/);
});

test("safe area has a long-press settings panel for switch scene mappings", () => {
  assert.match(source, /SETTINGS_LONG_PRESS_MS/);
  assert.match(source, /PickerMode::Settings/);
  assert.match(source, /PickerMode::SettingsMap/);
  assert.match(source, /drawSettingsPanel/);
  assert.match(source, /drawMappingPicker/);
  assert.match(source, /setGestureMappingAction/);
  assert.match(source, /TOUCH_RELEASE_DEBOUNCE_MS/);
  assert.match(source, /TOUCH_LONG_MOVE_LIMIT/);
});

test("knob pointer uses a visibly thicker marker", () => {
  assert.match(source, /POINTER_MARK_RADIUS = 4/);
});

test("firmware shows BLE MIDI status and routes FootCtrlPlus PC and CC messages", () => {
  assert.match(source, /FootCtrlPlus/);
  assert.match(source, /03b80e5a-ea5a-11e2-9e96-0800200c9a66/i);
  assert.match(source, /7772e5db-3868-4112-a1a9-f2669d106bf3/i);
  assert.match(source, /drawBluetoothIcon/);
  assert.match(source, /bleMidiConnected/);
  assert.match(source, /bleMidiStoredAddress/);
  assert.match(source, /runBleProgramChange/);
  assert.match(source, /forwardBleControlChange/);
  assert.match(source, /midiHandler\.sendControlChange\(channel, controller, value\)/);
});
