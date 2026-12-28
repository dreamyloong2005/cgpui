// Replay only the CSSStyleDeclaration operations used by the pinned helper
// scripts. An unexpected operation is an infrastructure failure, not a result.
(() => {
  "use strict";
  setup({output: false, explicit_done: true});
  const names = [];
  const seen = new Set();
  let valid = programs.length === nativeRows.length;
  function requireTrace(ok) {
    if (!ok) {
      valid = false;
      throw Error("unexpected native CSSOM operation");
    }
  }
  function accessor(row, id) {
    const [setter, value, getter, kind, supported, first, second] = row;
    const list = kind === "longhands";
    let assigned = false;
    let roundtrip = false;
    const properties = new Set();
    function read(key) {
      requireTrace(key === getter && assigned && !list);
      seen.add(id);
      return roundtrip ? second : first;
    }
    const style = new Proxy(Object.create(null), {
      get(_, key) {
        if (key === "getPropertyValue") return read;
        if (key === "length" && list) {
          if (assigned) seen.add(id);
          return properties.size;
        }
        return read(key);
      },
      set(_, key, text) {
        if (!text) {
          if (key === setter) properties.clear();
          else properties.delete(key);
          return true;
        }
        if (!assigned) {
          requireTrace(setter === key && value === text);
          assigned = true;
          if (list && first) for (const p of first.split(" ")) properties.add(p);
        } else {
          requireTrace(!roundtrip && key === getter && text === first);
          roundtrip = true;
        }
        return true;
      }
    });
    const target = {style};
    const computed = new Proxy(Object.create(null), {
      // The upstream helper tests property presence before CSS.supports.
      // A missing property ends the test here; a rejected value does not.
      has(_, key) {
        requireTrace(key === getter);
        if (supported === null) seen.add(id);
        return supported !== null;
      },
      get(_, key) { return read(key); }
    });
    return {
      document: {getElementById(key) { requireTrace(key === "target"); return target; }},
      getComputedStyle(node) { requireTrace(node === target); return computed; },
      CSS: {supports(key, text) {
        requireTrace(key === setter && text === value);
        if (!supported) seen.add(id);
        return supported === true;
      }}
    };
  }
  nativeRows.forEach(([path, rows], index) => {
    let next = 0, active;
    function register(fn, label) {
      const id = names.length;
      const name = path + ": " + label;
      names.push(name);
      requireTrace(next < rows.length);
      const api = accessor(rows[next++], id);
      test(() => {
        active = api;
        try { fn(); } finally { active = undefined; }
      }, name);
    }
    programs[index](helpers(
      {getElementById: key => active.document.getElementById(key)},
      node => active.getComputedStyle(node),
      {supports: (key, value) => active.CSS.supports(key, value)}, register));
    requireTrace(next === rows.length);
  });
  add_completion_callback((tests, status) => {
    const failures = [];
    tests.forEach((t, i) => {
      if (t.name !== names[i] || ![0, 1].includes(t.status)) valid = false;
      if (t.status === 1) failures.push([i, t.message]);
    });
    document.body.textContent = JSON.stringify({
      status: valid ? status.status : -1, count: tests.length, read: seen.size, failures
    });
  });
  done();
})();
