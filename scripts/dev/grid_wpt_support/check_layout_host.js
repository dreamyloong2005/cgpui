// Assertion bridge for unmodified check-layout-th.js and testharness.js.
// Only native measurements can satisfy an accessor. Never fall through to
// browser layout, including when a metric is missing from the transport.
(() => {
  "use strict";
  setup({output: false, explicit_done: true});
  const style = new WeakMap();
  const originalStyle = window.getComputedStyle;
  window.getComputedStyle = function(node, ...args) {
    if (!style.has(node)) return originalStyle.call(window, node, ...args);
    return style.get(node);
  };
  const offsets = {
    "data-offset-x": ["offsetLeft", 0],
    "data-offset-y": ["offsetTop", 1],
    "data-total-x": ["offsetLeft", 0],
    "data-total-y": ["offsetTop", 1],
    "data-expected-width": ["offsetWidth", 2],
    "data-expected-height": ["offsetHeight", 3],
    "data-expected-client-width": ["clientWidth", 2],
    "data-expected-client-height": ["clientHeight", 3]
  };
  const edges = ["marginTop", "marginRight", "marginBottom", "marginLeft",
                 "paddingTop", "paddingRight", "paddingBottom", "paddingLeft"];
  const stage = document.createElement("section");
  stage.hidden = true;
  document.body.replaceChildren(stage);
  const seen = new Set();
  let count = 0, dataCount = 0;
  const names = [];
  function flush() {
    if (!stage.firstChild) return;
    checkLayout(".native", false);
    stage.replaceChildren();
  }
  function relation(bounds, id, op, left, right, ascent) {
    const assertions = {assert_equals, assert_not_equals, assert_greater_than, assert_less_than};
    if (!Object.hasOwn(assertions, op)) throw Error("unsupported inline assertion");
    function operand(value) {
      if (ascent !== undefined) {
        const result = bounds[4 * value + 1] + ascent;
        if (!Number.isFinite(result)) throw Error("missing native DOMRect");
        return result;
      }
      if (Number.isInteger(value)) return value;
      const [index, axis, divisor] = value;
      const start = 4 * index + axis;
      const position = Math.round(bounds[start]);
      const extent = Math.round(bounds[start + 2]);
      if (!Number.isFinite(position + extent)) throw Error("missing native offset");
      return position + (divisor ? extent / divisor : 0);
    }
    const name = "native offset relation " + id;
    names.push(name);
    test(() => {
      const a = operand(left), b = operand(right);
      seen.add(id);
      assertions[op](a, b);
    }, name);
  }
  function install(obj, prop, value, id) {
    if (!Number.isFinite(value)) throw Error("missing native metric");
    Object.defineProperty(obj, prop, {get() {
      seen.add(id);
      return edges.includes(prop) ? String(value) + "px" : value;
    }});
  }
  for (const [bounds, usedEdges, checks, scroll] of nativeRows) {
    for (const [i, key, expected, ancestor, adjust, client] of checks) {
      if (key === "offset-relation" || key === "rect-baseline") {
        flush();
        relation(bounds, count++, expected, ancestor, adjust, client);
        continue;
      }
      const node = document.createElement("div");
      node.className = "native";
      node.setAttribute(key, expected);
      if (Object.hasOwn(offsets, key)) {
        const [prop, axis] = offsets[key];
        const origin = ancestor === null ? 0 : bounds[4 * ancestor + axis];
        install(node, prop, Math.round(bounds[4 * i + axis] - origin + adjust), count);
        if (key.startsWith("data-total-"))
          install(node, axis ? "clientTop" : "clientLeft", Math.round(client), count);
      } else if (key === "data-expected-scroll-width" || key === "data-expected-scroll-height") {
        const width = key.endsWith("-width");
        if (i !== 0 || adjust !== 0 || ancestor !== null) throw Error("invalid scroll metric");
        install(node, width ? "scrollWidth" : "scrollHeight", Math.round(scroll[width ? 0 : 1]), count);
      } else if (key.startsWith("data-expected-bounding-client-rect-")) {
        const rect = {};
        const prop = key.split("-").pop();
        const axis = prop === "width" ? 2 : 3;
        install(rect, prop, bounds[4 * i + axis] + adjust, count);
        node.getBoundingClientRect = () => rect;
      } else {
        const prop = key.slice("data-expected-".length).replace(/-(.)/g, (_, c) => c.toUpperCase());
        const values = {};
        if (!edges.includes(prop)) throw Error("unknown native edge");
        install(values, prop, usedEdges[8 * i + edges.indexOf(prop)] + adjust, count);
        style.set(node, values);
      }
      stage.append(node);
      names.push(".native " + (++dataCount));
      count++;
    }
  }
  add_completion_callback((tests, status) => {
    const failures = [];
    let valid = tests.length === count;
    tests.forEach((test, index) => {
      if (test.name !== names[index] || ![0, 1].includes(test.status)) valid = false;
      if (test.status !== 0) failures.push([index, test.message]);
    });
    document.body.textContent = JSON.stringify({
      status: valid ? status.status : -1, count: tests.length, read: seen.size, failures
    });
  });
  flush();
  done();
})();
