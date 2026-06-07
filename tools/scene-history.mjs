export class SceneHistory {
  constructor(capacity) {
    if (!Number.isInteger(capacity) || capacity <= 0) {
      throw new Error("capacity must be a positive integer");
    }
    this.capacity = capacity;
    this.entries = [];
    this.cursor = -1;
  }

  runScene(sceneIndex) {
    if (this.cursor >= 0 && this.entries[this.cursor] === sceneIndex) {
      return sceneIndex;
    }
    if (this.cursor < this.entries.length - 1) {
      this.entries.splice(this.cursor + 1);
    }
    this.entries.push(sceneIndex);
    if (this.entries.length > this.capacity) {
      this.entries.shift();
    }
    this.cursor = this.entries.length - 1;
    return sceneIndex;
  }

  previous() {
    if (this.cursor <= 0) {
      return null;
    }
    this.cursor--;
    return this.entries[this.cursor];
  }

  next() {
    if (this.cursor < 0 || this.cursor >= this.entries.length - 1) {
      return null;
    }
    this.cursor++;
    return this.entries[this.cursor];
  }
}
