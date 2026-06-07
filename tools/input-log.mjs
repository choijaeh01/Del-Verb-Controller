export class InputLog {
  constructor(capacity) {
    if (!Number.isInteger(capacity) || capacity <= 0) {
      throw new Error("capacity must be a positive integer");
    }
    this.capacity = capacity;
    this.events = new Array(capacity);
    this.head = 0;
    this.count = 0;
  }

  push(event) {
    this.events[this.head] = { ...event };
    this.head = (this.head + 1) % this.capacity;
    this.count = Math.min(this.count + 1, this.capacity);
  }

  clear() {
    this.events.fill(undefined);
    this.head = 0;
    this.count = 0;
  }

  toJSON() {
    const chronological = [];
    const first = (this.head + this.capacity - this.count) % this.capacity;
    for (let offset = 0; offset < this.count; offset++) {
      chronological.push(this.events[(first + offset) % this.capacity]);
    }
    return {
      count: this.count,
      capacity: this.capacity,
      events: chronological,
    };
  }
}
