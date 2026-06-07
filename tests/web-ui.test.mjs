import assert from "node:assert/strict";
import test from "node:test";
import { readFile } from "node:fs/promises";

const webIndex = await readFile(new URL("../include/WebIndex.h", import.meta.url), "utf8");

test("web UI exposes config import and export controls", () => {
  assert.match(webIndex, /id="importConfig"/);
  assert.match(webIndex, /id="exportConfig"/);
  assert.match(webIndex, /delverb-ctrl-config\.json/);
});

test("web UI exposes no-op and scene history mapping actions", () => {
  assert.match(webIndex, /Previous Scene/);
  assert.match(webIndex, /Next Scene/);
  assert.match(webIndex, /None/);
  assert.match(webIndex, /action: "scene"/);
});

test("web UI exposes BLE program-change scene mapping controls", () => {
  assert.match(webIndex, /BLE PC Mapping/);
  assert.match(webIndex, /renderPcMappings/);
  assert.match(webIndex, /config\.ble\.pcMappings/);
  assert.match(webIndex, /FootCtrlPlus/);
});
