'use strict';
(function (root, factory) {
  const MutationQueue = factory();
  if (typeof module === 'object' && module.exports) module.exports = MutationQueue;
  if (root) root.ConfigMutationQueue = MutationQueue;
})(typeof globalThis !== 'undefined' ? globalThis : this, function () {
  class ConfigMutationQueue {
    constructor(onChange = () => {}) {
      this.onChange = onChange;
      this.nextId = 0;
      this.pending = [];
      this.history = [];
      this.active = null;
      this.running = false;
    }

    enqueue(label, run) {
      const item = { id: ++this.nextId, label, state: 'queued', error: '', run };
      this.history.push(item);
      let resolve;
      let reject;
      const promise = new Promise((ok, fail) => { resolve = ok; reject = fail; });
      item.resolve = resolve;
      item.reject = reject;
      this.pending.push(item);
      this.publish();
      void this.drain();
      return { id: item.id, promise };
    }

    snapshot() {
      return {
        active_id: this.active ? this.active.id : null,
        pending: this.pending.length,
        history: this.history.map(item => ({
          id: item.id, label: item.label, state: item.state, error: item.error
        }))
      };
    }

    publish() {
      this.onChange(this.snapshot());
    }

    async drain() {
      if (this.running) return;
      this.running = true;
      while (this.pending.length) {
        const item = this.pending.shift();
        this.active = item;
        item.state = 'running';
        this.publish();
        try {
          const result = await item.run(item.id);
          item.state = 'completed';
          item.resolve(result);
        } catch (error) {
          item.state = 'failed';
          item.error = error && error.message ? error.message : String(error);
          item.reject(error);
        }
        this.active = null;
        this.publish();
      }
      this.running = false;
      this.publish();
    }
  }
  return ConfigMutationQueue;
});
