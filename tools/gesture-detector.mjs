const DEBOUNCE_MS = 25;
const DOUBLE_MS = 330;
const LONG_MS = 800;
const BOTH_WINDOW_MS = 120;

class LatchedInput {
  active = false;
  inactiveSince = null;

  update(timeMs, rawActive) {
    if (rawActive) {
      this.inactiveSince = null;
      if (!this.active) {
        this.active = true;
        return { active: true, changed: true };
      }
      return { active: true, changed: false };
    }

    if (!this.active) {
      this.inactiveSince = null;
      return { active: false, changed: false };
    }

    if (this.inactiveSince === null) {
      this.inactiveSince = timeMs;
      return { active: true, changed: false };
    }

    if (timeMs - this.inactiveSince >= DEBOUNCE_MS) {
      this.active = false;
      this.inactiveSince = null;
      return { active: false, changed: true };
    }

    return { active: true, changed: false };
  }

  reset(active = false) {
    this.active = active;
    this.inactiveSince = null;
  }
}

class GestureInput {
  constructor(singleGesture, doubleGesture, longGesture) {
    this.singleGesture = singleGesture;
    this.doubleGesture = doubleGesture;
    this.longGesture = longGesture;
    this.input = new LatchedInput();
    this.reset();
  }

  reset() {
    this.pressed = false;
    this.longSent = false;
    this.clickCount = 0;
    this.downAt = 0;
    this.lastUpAt = 0;
  }

  resetAll(active = false) {
    this.input.reset(active);
    this.reset();
  }
}

export class GestureDetector {
  constructor() {
    this.di0 = new GestureInput("di0_single", "di0_double", "di0_long");
    this.di1 = new GestureInput("di1_single", "di1_double", "di1_long");
    this.bothActive = false;
    this.firstDownAt = 0;
  }

  update(timeMs, rawDi0, rawDi1) {
    const events = [];
    if (rawDi0 || rawDi1) {
      if (this.firstDownAt === 0) this.firstDownAt = timeMs;
    }

    if (rawDi0 && rawDi1 && !this.bothActive && timeMs - this.firstDownAt <= BOTH_WINDOW_MS) {
      this.bothActive = true;
      this.di0.resetAll(true);
      this.di1.resetAll(true);
      events.push("both_press");
    }

    if (this.bothActive) {
      this.di0.input.update(timeMs, rawDi0);
      this.di1.input.update(timeMs, rawDi1);
      if (!rawDi0 && !rawDi1) {
        this.bothActive = false;
        this.firstDownAt = 0;
        this.di0.resetAll(false);
        this.di1.resetAll(false);
      }
      return events;
    }

    events.push(...this.#handleInput(timeMs, this.di0, rawDi0));
    events.push(...this.#handleInput(timeMs, this.di1, rawDi1));
    return events;
  }

  #handleInput(timeMs, input, rawActive) {
    const events = [];
    const { active, changed } = input.input.update(timeMs, rawActive);

    if (changed && active) {
      input.pressed = true;
      input.longSent = false;
      input.downAt = timeMs;
      if (this.firstDownAt === 0) this.firstDownAt = timeMs;
    }

    if (input.pressed && !input.longSent && active && timeMs - input.downAt >= LONG_MS) {
      input.longSent = true;
      input.clickCount = 0;
      events.push(input.longGesture);
    }

    if (changed && !active && input.pressed) {
      input.pressed = false;
      if (!input.longSent) {
        input.clickCount++;
        input.lastUpAt = timeMs;
      }
      if (!this.di0.pressed && !this.di1.pressed) {
        this.firstDownAt = 0;
      }
    }

    if (input.clickCount > 0 && timeMs - input.lastUpAt > DOUBLE_MS) {
      events.push(input.clickCount >= 2 ? input.doubleGesture : input.singleGesture);
      input.clickCount = 0;
    }

    return events;
  }
}
