export const GESTURES = Object.freeze([
  "di0_single",
  "di0_double",
  "di0_long",
  "di1_single",
  "di1_double",
  "di1_long",
  "both_press",
]);

export const DELVERB_CC = new Set([
  0,
  12,
  13,
  14,
  15,
  19,
  20,
  22,
  23,
  24,
  25,
  26,
  27,
  28,
]);

export function normalizeMapping(mapping) {
  if (Number.isInteger(mapping)) {
    return { action: "scene", scene: mapping };
  }
  assertObject(mapping, "mapping");
  if (mapping.action === "scene") {
    if (!Number.isInteger(mapping.scene)) {
      throw new Error("scene mapping requires integer scene");
    }
    return { action: "scene", scene: mapping.scene };
  }
  if (mapping.action === "none" || mapping.action === "previous" || mapping.action === "next") {
    return { action: mapping.action };
  }
  throw new Error(`unsupported mapping action ${mapping.action}`);
}

export function validateControllerConfig(config) {
  assertObject(config, "config");

  if (config.version !== 1) {
    throw new Error("config.version must be 1");
  }

  if (!Number.isInteger(config.midiChannel) || config.midiChannel < 1 || config.midiChannel > 16) {
    throw new Error("midiChannel must be an integer from 1 to 16");
  }

  assertObject(config.mappings, "mappings");
  if (!Array.isArray(config.scenes) || config.scenes.length === 0 || config.scenes.length > 16) {
    throw new Error("scenes must contain 1 to 16 items");
  }

  for (const gesture of GESTURES) {
    if (!(gesture in config.mappings)) {
      throw new Error(`missing mapping for ${gesture}`);
    }
    const mapping = normalizeMapping(config.mappings[gesture]);
    if (mapping.action === "scene" && (mapping.scene < 0 || mapping.scene >= config.scenes.length)) {
      throw new Error(`mapping for ${gesture} points to invalid scene ${mapping.scene}`);
    }
  }

  validateBleConfig(config.ble, config.scenes.length);

  for (const [index, scene] of config.scenes.entries()) {
    validateScene(scene, index);
  }

  return true;
}

function validateScene(scene, index) {
  assertObject(scene, `scene ${index}`);
  if (typeof scene.name !== "string" || scene.name.trim().length === 0 || scene.name.length > 31) {
    throw new Error(`scene ${index} requires a 1-31 character name`);
  }
  if (!Array.isArray(scene.steps) || scene.steps.length === 0 || scene.steps.length > 16) {
    throw new Error(`scene ${index} requires 1-16 steps`);
  }

  for (const [stepIndex, step] of scene.steps.entries()) {
    assertObject(step, `scene ${index} step ${stepIndex}`);
    if (!Number.isInteger(step.cc) || !DELVERB_CC.has(step.cc)) {
      throw new Error(`scene ${index} step ${stepIndex} uses unsupported CC ${step.cc}`);
    }
    if (!Number.isInteger(step.value) || step.value < 0 || step.value > 127) {
      throw new Error(`scene ${index} step ${stepIndex} value must be 0-127`);
    }
    if (!Number.isInteger(step.delayMs) || step.delayMs < 0 || step.delayMs > 5000) {
      throw new Error(`scene ${index} step ${stepIndex} delayMs must be 0-5000`);
    }
  }
}

function validateBleConfig(ble, sceneCount) {
  if (ble === undefined) return;
  assertObject(ble, "ble");
  if (typeof ble.deviceName !== "string" || ble.deviceName.trim().length === 0 || ble.deviceName.length > 31) {
    throw new Error("ble.deviceName must be a 1-31 character string");
  }
  assertObject(ble.pcMappings, "ble.pcMappings");
  for (const [program, mappingValue] of Object.entries(ble.pcMappings)) {
    if (!/^(?:[0-9]|[1-9][0-9]|1[01][0-9]|12[0-7])$/.test(program)) {
      throw new Error(`invalid BLE program ${program}`);
    }
    const mapping = normalizeMapping(mappingValue);
    if (mapping.action === "scene" && (mapping.scene < 0 || mapping.scene >= sceneCount)) {
      throw new Error(`BLE program ${program} points to invalid scene ${mapping.scene}`);
    }
  }
}

function assertObject(value, name) {
  if (value === null || typeof value !== "object" || Array.isArray(value)) {
    throw new Error(`${name} must be an object`);
  }
}
