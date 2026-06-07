export const ALGORITHM_CCS = Object.freeze([14, 15]);
export const ALGORITHM_DELAY_MS = 110;
export const MIN_CC_DELAY_MS = 50;

export function isAlgorithmCc(cc) {
  return ALGORITHM_CCS.includes(cc);
}

export function normalizedDelayForCc(cc, delayMs = 0) {
  return isAlgorithmCc(cc) ? ALGORITHM_DELAY_MS : Math.max(delayMs, MIN_CC_DELAY_MS);
}

export function normalizeSceneSteps(steps) {
  const algorithms = [];
  const rest = [];
  for (const step of steps) {
    const normalized = { ...step, delayMs: normalizedDelayForCc(step.cc, step.delayMs ?? 0) };
    if (isAlgorithmCc(step.cc)) {
      algorithms.push(normalized);
    } else {
      rest.push(normalized);
    }
  }

  algorithms.sort((a, b) => ALGORITHM_CCS.indexOf(a.cc) - ALGORITHM_CCS.indexOf(b.cc));
  return [...algorithms, ...rest];
}
