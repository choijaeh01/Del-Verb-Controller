import assert from "node:assert/strict";
import test from "node:test";

import { SceneHistory } from "../tools/scene-history.mjs";

test("scene history moves backward and forward without duplicating history", () => {
  const history = new SceneHistory(8);

  assert.equal(history.runScene(0), 0);
  assert.equal(history.runScene(3), 3);
  assert.equal(history.runScene(5), 5);
  assert.equal(history.previous(), 3);
  assert.equal(history.previous(), 0);
  assert.equal(history.previous(), null);
  assert.equal(history.next(), 3);
  assert.equal(history.next(), 5);
  assert.equal(history.next(), null);
  assert.deepEqual(history.entries, [0, 3, 5]);
});

test("running a new scene after previous drops the forward branch", () => {
  const history = new SceneHistory(8);

  history.runScene(0);
  history.runScene(1);
  history.runScene(2);
  assert.equal(history.previous(), 1);
  assert.equal(history.runScene(4), 4);

  assert.deepEqual(history.entries, [0, 1, 4]);
  assert.equal(history.next(), null);
});

test("history ignores consecutive duplicate scene runs", () => {
  const history = new SceneHistory(8);

  history.runScene(2);
  history.runScene(2);

  assert.deepEqual(history.entries, [2]);
  assert.equal(history.previous(), null);
});
