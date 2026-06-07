import assert from "node:assert/strict";
import test from "node:test";

import {
  ALGORITHM_DELAY_MS,
  MIN_CC_DELAY_MS,
  normalizeSceneSteps,
  normalizedDelayForCc,
} from "../tools/scene-steps.mjs";

test("algorithm CCs are moved to the beginning and use a fixed post-select delay", () => {
  const steps = normalizeSceneSteps([
    { cc: 22, value: 36, delayMs: 10 },
    { cc: 15, value: 1, delayMs: 0 },
    { cc: 24, value: 34, delayMs: 90 },
    { cc: 14, value: 2, delayMs: 500 },
  ]);

  assert.deepEqual(steps.map((step) => step.cc), [14, 15, 22, 24]);
  assert.deepEqual(steps.map((step) => step.delayMs), [ALGORITHM_DELAY_MS, ALGORITHM_DELAY_MS, MIN_CC_DELAY_MS, 90]);
});

test("non-algorithm CCs keep larger delays but are clamped to at least 50ms", () => {
  assert.equal(normalizedDelayForCc(14, 0), 110);
  assert.equal(normalizedDelayForCc(15, 999), 110);
  assert.equal(normalizedDelayForCc(22, 0), 50);
  assert.equal(normalizedDelayForCc(28, 120), 120);
});
