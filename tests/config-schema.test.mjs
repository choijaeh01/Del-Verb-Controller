import assert from "node:assert/strict";
import test from "node:test";
import { readFile } from "node:fs/promises";

import {
  DELVERB_CC,
  GESTURES,
  normalizeMapping,
  validateControllerConfig,
} from "../tools/config-schema.mjs";

const config = JSON.parse(
  await readFile(new URL("../config/default_config.json", import.meta.url), "utf8"),
);
const defaultConfigHeader = await readFile(new URL("../include/DefaultConfig.h", import.meta.url), "utf8");
const embeddedConfig = JSON.parse(defaultConfigHeader.match(/R"json\(([\s\S]*)\)json";/)[1]);

const expectedDefaultScenes = [
  ["Warm Rhythm", { 14: 0, 15: 0, 19: 1, 20: 1, 25: 0, 24: 18, 22: 14, 26: 48, 27: 35, 28: 18 }],
  ["Open Chord Plate", { 14: 0, 15: 1, 19: 1, 20: 1, 25: 0, 24: 26, 22: 20, 26: 55, 27: 70, 28: 34 }],
  ["Dotted 8th Arp", { 14: 2, 15: 1, 19: 1, 20: 1, 25: 1, 24: 38, 22: 32, 26: 64, 27: 78, 28: 28 }],
  ["Ambient Fingerpick", { 14: 1, 15: 2, 19: 1, 20: 1, 25: 4, 24: 54, 22: 38, 26: 42, 27: 90, 28: 58 }],
  ["Heavy Tight", { 14: 0, 15: 0, 19: 0, 20: 1, 25: 0, 24: 0, 22: 0, 26: 50, 27: 20, 28: 10 }],
  ["Heavy Wide", { 14: 0, 15: 1, 19: 1, 20: 1, 25: 2, 24: 16, 22: 18, 26: 46, 27: 65, 28: 24 }],
  ["Lead Focus", { 14: 2, 15: 1, 19: 1, 20: 1, 25: 4, 24: 42, 22: 34, 26: 70, 27: 72, 28: 36 }],
  ["Epic Lead", { 14: 2, 15: 2, 19: 1, 20: 1, 25: 5, 24: 58, 22: 42, 26: 74, 27: 88, 28: 64 }],
];

test("default config has one mapping action for every supported gesture", () => {
  validateControllerConfig(config);

  assert.deepEqual(
    Object.keys(config.mappings).sort(),
    [...GESTURES].sort(),
  );

  for (const mapping of Object.values(config.mappings)) {
    const normalized = normalizeMapping(mapping);
    assert.ok(["scene", "none", "previous", "next"].includes(normalized.action));
    if (normalized.action === "scene") {
      assert.equal(Number.isInteger(normalized.scene), true);
      assert.equal(normalized.scene >= 0 && normalized.scene < config.scenes.length, true);
    }
  }
});

test("default config maps FootCtrlPlus BLE program changes to scenes", () => {
  validateControllerConfig(config);

  assert.equal(config.ble.deviceName, "FootCtrlPlus");
  assert.deepEqual(
    Object.fromEntries(Object.entries(config.ble.pcMappings).map(([program, mapping]) => [program, normalizeMapping(mapping)])),
    {
      0: { action: "scene", scene: 0 },
      1: { action: "scene", scene: 1 },
      2: { action: "scene", scene: 2 },
      3: { action: "scene", scene: 3 },
      4: { action: "scene", scene: 4 },
      5: { action: "scene", scene: 5 },
      6: { action: "scene", scene: 6 },
      7: { action: "scene", scene: 7 },
    },
  );
});

test("default scenes only use documented DelVerb CC numbers on MIDI channel 2", () => {
  validateControllerConfig(config);

  assert.equal(config.midiChannel, 2);
  assert.equal(config.switchActiveLevel, 0);
  assert.equal(config.scenes.length, 8);

  for (const scene of config.scenes) {
    assert.equal(typeof scene.name, "string");
    assert.equal(scene.name.length > 0, true);
    assert.equal(scene.steps.length > 0, true);

    for (const step of scene.steps) {
      assert.ok(DELVERB_CC.has(step.cc), `unexpected CC ${step.cc}`);
      assert.equal(step.value >= 0 && step.value <= 127, true);
      assert.equal(step.delayMs >= 0 && step.delayMs <= 5000, true);
    }
  }
});

test("default scenes match the requested eight DelVerb presets", () => {
  assert.deepEqual(config.scenes.map((scene) => scene.name), expectedDefaultScenes.map(([name]) => name));

  for (const [index, [, expectedSteps]] of expectedDefaultScenes.entries()) {
    const actualSteps = Object.fromEntries(config.scenes[index].steps.map((step) => [step.cc, step.value]));
    assert.deepEqual(actualSteps, expectedSteps);
    assert.deepEqual(config.scenes[index].steps.map((step) => step.cc), [14, 15, 19, 20, 25, 24, 22, 26, 27, 28]);
    assert.deepEqual(config.scenes[index].steps.map((step) => step.delayMs), [110, 110, 50, 50, 50, 50, 50, 50, 50, 50]);
  }
});

test("embedded default config uses active-low switch inputs", () => {
  assert.match(defaultConfigHeader, /"switchActiveLevel": 0/);
});

test("embedded default config matches the editable default config file", () => {
  assert.deepEqual(embeddedConfig, config);
});

test("mapping actions support none and history navigation", () => {
  const candidate = structuredClone(config);
  candidate.mappings.di0_single = { action: "none" };
  candidate.mappings.di0_double = { action: "previous" };
  candidate.mappings.di1_double = { action: "next" };
  candidate.mappings.di1_single = { action: "scene", scene: 3 };

  assert.equal(validateControllerConfig(candidate), true);
  assert.deepEqual(normalizeMapping(candidate.mappings.di0_single), { action: "none" });
  assert.deepEqual(normalizeMapping(candidate.mappings.di0_double), { action: "previous" });
  assert.deepEqual(normalizeMapping(candidate.mappings.di1_double), { action: "next" });
  assert.deepEqual(normalizeMapping(candidate.mappings.di1_single), { action: "scene", scene: 3 });
});

test("legacy numeric mappings are still accepted as scene actions", () => {
  assert.deepEqual(normalizeMapping(2), { action: "scene", scene: 2 });
  const candidate = structuredClone(config);
  candidate.mappings.di0_single = 2;

  assert.equal(validateControllerConfig(candidate), true);
});
