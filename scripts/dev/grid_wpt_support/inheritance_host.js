// Closed, sequential DOM facade for the pinned inheritance-testcommon.js.
// Verify the identity and input declaration blocks of every native getter.
(() => {
  "use strict";
  setup({output: false, explicit_done: true});
  let index = 0, valid = true;
  const names = [], reads = new Set();
  function requireTrace(ok) {
    if (!ok) {
      valid = false;
      throw Error("unexpected WPT inheritance access");
    }
  }
  function node(id) { return {id, style: Object.create(null)}; }
  const container = node("container"), target = node("target");
  const dom = {getElementById(id) {
    requireTrace(id === "container" || id === "target");
    return id === "container" ? container : target;
  }};
  function declaration(el, key) {
    return el.style[key] ? key + ":" + el.style[key] : "";
  }
  function computed(el) {
    requireTrace(el === target || el === container);
    return new Proxy(Object.create(null), {
      has(_, key) { return index < nativeRows.length && nativeRows[index][0] === key; },
      get(_, key) {
        requireTrace(index < nativeRows.length);
        const [property, id, parent, child, value] = nativeRows[index++];
        requireTrace(el.id === id && key === property && declaration(el, key) === child &&
                     (el === target ? declaration(container, key) : "") === parent);
        reads.add(names.length - 1);
        return value;
      }
    });
  }
  run(dom, computed, (fn, name) => {
    const end = index + (names.length % 2 ? 5 : 1);
    names.push(name);
    test(() => {
      fn();
      requireTrace(index === end);
    }, name);
    // A failed assertion can end a test early; never let it consume
    // another property's trace or leak its styles to the next test.
    if (index > end) valid = false;
    index = end;
    container.style = Object.create(null);
    target.style = Object.create(null);
  });
  add_completion_callback((tests, status) => {
    const failures = [];
    tests.forEach((t, i) => {
      if (t.name !== names[i] || ![0, 1].includes(t.status)) valid = false;
      if (t.status === 1) failures.push([i, t.message]);
    });
    document.body.textContent = JSON.stringify({
      status: valid ? status.status : -1, count: tests.length, read: reads.size,
      rows: index, failures
    });
  });
  done();
})();
