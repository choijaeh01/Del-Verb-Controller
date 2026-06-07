import assert from "node:assert/strict";
import test from "node:test";

import { GestureDetector } from "../tools/gesture-detector.mjs";

function feed(detector, samples) {
  const events = [];
  for (const [timeMs, di0, di1] of samples) {
    events.push(...detector.update(timeMs, di0, di1));
  }
  return events;
}

test("di0 long press survives short inactive samples while held", () => {
  const detector = new GestureDetector();
  const samples = [
    [0, false, false],
    [10, true, false],
    [120, false, false],
    [130, true, false],
    [300, false, false],
    [310, true, false],
    [825, true, false],
    [840, true, false],
  ];

  assert.deepEqual(feed(detector, samples), ["di0_long"]);
});

test("di1 single press fires after release and double window", () => {
  const detector = new GestureDetector();
  const events = feed(detector, [
    [0, false, false],
    [10, false, true],
    [80, false, true],
    [90, false, false],
    [120, false, false],
    [470, false, false],
  ]);

  assert.deepEqual(events, ["di1_single"]);
});

test("di0 double press fires one double event", () => {
  const detector = new GestureDetector();
  const events = feed(detector, [
    [0, false, false],
    [10, true, false],
    [80, false, false],
    [120, false, false],
    [180, true, false],
    [240, false, false],
    [275, false, false],
    [620, false, false],
  ]);

  assert.deepEqual(events, ["di0_double"]);
});

test("both press fires without also emitting individual gestures", () => {
  const detector = new GestureDetector();
  const events = feed(detector, [
    [0, false, false],
    [10, true, false],
    [40, true, true],
    [100, true, true],
    [140, false, false],
    [180, false, false],
    [520, false, false],
  ]);

  assert.deepEqual(events, ["both_press"]);
});
