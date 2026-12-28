// The two programs only access the named offset/scroll getters or read
// the two computed track lists before and after a direction change.
(() => {
  "use strict";
  setup({output: false, explicit_done: true});
  let valid = programs.length === nativeRows.length;
  let read = 0;
  const names = [];
  function requireTrace(ok) {
    if (!ok) { valid = false; throw Error("Unexpected viewport accessor"); }
  }
  programs.forEach((program, file) => {
    const rows = nativeRows[file];
    let index = 0, n = 0, changed = false;
    const access = key => {
      const [target, change, value] = rows[index];
      requireTrace(target === key && !n);
      const pair = value.split(change ? "\x1e" : " ");
      requireTrace(pair.length === 2);
      const fields = change ? ["grid-template-columns", "grid-template-rows"]
          : key === "out-of-flow" ? ["offsetTop", "offsetHeight"] : ["scrollWidth", "scrollHeight"];
      const get = k => {
        requireTrace(k === fields[n] && (!change || changed === !!n));
        if (!n) read++;
        return change ? pair[n++] : Number(pair[n++]);
      };
      if (!change) return new Proxy({}, {get: (_, key) => get(key)});
      return {style: {set gridLanesDirection(v) {
        requireTrace(n === 1 && !changed && change === "grid-lanes-direction:" + v);
        changed = true;
      }}, getPropertyValue: get};
    };
    const doc = {querySelector: access, getElementById: access};
    program(doc, {getComputedStyle: target => target}, (fn, description) => {
      const name = file + ":" + index + " " + (description || "");
      names.push(name);
      test(() => {
        fn();
        // A failing first assertion can short-circuit the second getter;
        // a successful test must have read both values, in order.
        requireTrace(n === 2);
      }, name);
      index++;
      n = 0;
    });
    if (index !== rows.length) valid = false;
  });
  add_completion_callback((tests, status) => {
    const failures = [];
    tests.forEach((t, i) => {
      if (t.name !== names[i] || ![0, 1].includes(t.status)) valid = false;
      if (t.status === 1) failures.push([i, t.message]);
    });
    document.body.textContent = JSON.stringify({
      status: valid ? status.status : -1, count: tests.length, read, failures
    });
  });
  done();
})();
