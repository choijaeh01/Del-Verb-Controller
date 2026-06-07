import assert from "node:assert/strict";
import test from "node:test";

import { InputLog } from "../tools/input-log.mjs";

test("input log keeps events in chronological order after wrapping", () => {
  const log = new InputLog(3);

  log.push({ t: 10, type: "raw", label: "di0" });
  log.push({ t: 20, type: "press", label: "di0" });
  log.push({ t: 30, type: "release", label: "di0" });
  log.push({ t: 40, type: "gesture", label: "di0_single" });

  assert.deepEqual(
    log.toJSON().events.map((event) => event.t),
    [20, 30, 40],
  );
});

test("input log clear removes previous button pattern evidence", () => {
  const log = new InputLog(4);

  log.push({ t: 10, type: "raw", label: "di1" });
  log.clear();

  assert.deepEqual(log.toJSON().events, []);
  assert.equal(log.toJSON().count, 0);
});

test("input log snapshots raw, active, pressed, click, and both state", () => {
  const log = new InputLog(4);

  log.push({
    t: 12,
    type: "press",
    label: "di0",
    raw0: true,
    raw1: false,
    active0: true,
    active1: false,
    pressed0: true,
    pressed1: false,
    clicks0: 0,
    clicks1: 0,
    both: false,
  });

  assert.deepEqual(log.toJSON().events[0], {
    t: 12,
    type: "press",
    label: "di0",
    raw0: true,
    raw1: false,
    active0: true,
    active1: false,
    pressed0: true,
    pressed1: false,
    clicks0: 0,
    clicks1: 0,
    both: false,
  });
});
