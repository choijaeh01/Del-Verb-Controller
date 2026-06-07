import { normalizeSceneSteps, normalizedDelayForCc } from "./scene-steps.mjs";

const KNOB_CCS = Object.freeze([22, 23, 24, 26, 27, 28]);
export const TOUCH_MOVE_PIXELS_PER_STEP = 20;

export class SceneDraft {
  constructor(scene) {
    this.values = new Map();
    for (const step of scene.steps) {
      if (KNOB_CCS.includes(step.cc) || step.cc === 14 || step.cc === 15) {
        this.values.set(step.cc, step.value);
      }
    }
  }

  valueFor(cc) {
    return this.values.get(cc) ?? -1;
  }

  setCc(cc, value) {
    this.values.set(cc, clamp(value, 0, 127));
  }

  adjustCc(cc, delta) {
    const current = this.valueFor(cc);
    this.setCc(cc, (current < 0 ? 0 : current) + delta);
  }

  cycleDelayAlgorithm() {
    const next = ((this.valueFor(14) < 0 ? 0 : this.valueFor(14)) + 1) % 3;
    this.values.set(14, next);
    return next;
  }

  cycleReverbAlgorithm() {
    const next = ((this.valueFor(15) < 0 ? 0 : this.valueFor(15)) + 1) % 3;
    this.values.set(15, next);
    return next;
  }

  saveTo(scene) {
    for (const [cc, value] of this.values) {
      const step = scene.steps.find((candidate) => candidate.cc === cc);
      if (step) {
        step.value = value;
        step.delayMs = normalizedDelayForCc(cc, step.delayMs ?? 0);
      } else {
        scene.steps.push({ cc, value, delayMs: normalizedDelayForCc(cc, 0) });
      }
    }
    scene.steps = normalizeSceneSteps(scene.steps);
  }
}

export class TouchTapGate {
  constructor(cooldownMs) {
    this.cooldownMs = cooldownMs;
    this.lastAcceptedAt = null;
  }

  shouldAccept(nowMs) {
    if (this.lastAcceptedAt === null || nowMs - this.lastAcceptedAt >= this.cooldownMs) {
      this.lastAcceptedAt = nowMs;
      return true;
    }
    return false;
  }
}

export function swipePixelsToValueDelta(pixels, pixelsPerStep = TOUCH_MOVE_PIXELS_PER_STEP) {
  const steps = pixels < 0 ? Math.ceil(pixels / pixelsPerStep) : Math.floor(pixels / pixelsPerStep);
  return Object.is(steps, -0) ? 0 : steps;
}

function clamp(value, min, max) {
  return Math.max(min, Math.min(max, value));
}
