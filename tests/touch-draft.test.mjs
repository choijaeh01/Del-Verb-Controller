import assert from "node:assert/strict";
import test from "node:test";

import { SceneDraft, TouchTapGate, swipePixelsToValueDelta } from "../tools/touch-draft.mjs";

const scene = {
  name: "Plate Clean",
  steps: [
    { cc: 14, value: 2, delayMs: 10 },
    { cc: 15, value: 1, delayMs: 10 },
    { cc: 22, value: 36, delayMs: 10 },
    { cc: 23, value: 28, delayMs: 10 },
    { cc: 24, value: 34, delayMs: 10 },
    { cc: 28, value: 42, delayMs: 0 },
  ],
};

test("draft knob edits do not mutate the original scene until saved", () => {
  const draft = new SceneDraft(scene);

  draft.adjustCc(23, 7);

  assert.equal(scene.steps.find((step) => step.cc === 23).value, 28);
  assert.equal(draft.valueFor(23), 35);
});

test("saving a draft overwrites or appends scene steps", () => {
  const target = structuredClone(scene);
  const draft = new SceneDraft(target);

  draft.adjustCc(23, 10);
  draft.adjustCc(26, 64);
  draft.saveTo(target);

  assert.equal(target.steps.find((step) => step.cc === 23).value, 38);
  assert.equal(target.steps.find((step) => step.cc === 26).value, 64);
});

test("algorithm taps cycle delay and reverb select values", () => {
  const draft = new SceneDraft(scene);

  assert.equal(draft.cycleDelayAlgorithm(), 0);
  assert.equal(draft.cycleDelayAlgorithm(), 1);
  assert.equal(draft.cycleReverbAlgorithm(), 2);
  assert.equal(draft.cycleReverbAlgorithm(), 0);
});

test("touch tap gate suppresses duplicate release taps inside the cooldown window", () => {
  const gate = new TouchTapGate(250);

  assert.equal(gate.shouldAccept(1000), true);
  assert.equal(gate.shouldAccept(1100), false);
  assert.equal(gate.shouldAccept(1249), false);
  assert.equal(gate.shouldAccept(1250), true);
});

test("swipe editing requires deliberate movement before changing a knob value", () => {
  assert.equal(swipePixelsToValueDelta(8), 0);
  assert.equal(swipePixelsToValueDelta(19), 0);
  assert.equal(swipePixelsToValueDelta(20), 1);
  assert.equal(swipePixelsToValueDelta(43), 2);
  assert.equal(swipePixelsToValueDelta(-19), 0);
  assert.equal(swipePixelsToValueDelta(-20), -1);
});
