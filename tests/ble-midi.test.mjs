import assert from "node:assert/strict";
import test from "node:test";

import { parseBleMidiPacket, routeBleMidiPacket } from "../tools/ble-midi.mjs";

test("BLE MIDI packets expose program changes and control changes", () => {
  const routed = routeBleMidiPacket([
    0x80,
    0x80, 0xc1, 0x03,
    0x81, 0xb1, 0x22, 0x45,
  ]);

  assert.deepEqual(routed, [
    { type: "pc", channel: 2, program: 3 },
    { type: "cc", channel: 2, cc: 34, value: 69 },
  ]);
});

test("BLE MIDI parser supports running status after timestamps", () => {
  assert.deepEqual(parseBleMidiPacket([0x80, 0x80, 0xb0, 22, 10, 0x81, 23, 11]), [
    [0xb0, 22, 10],
    [0xb0, 23, 11],
  ]);
});
