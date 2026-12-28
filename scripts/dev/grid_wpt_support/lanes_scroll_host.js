// Each assert_equals is its own WPT test: a mismatch must not short-circuit
// a later write, read or assertion from either of the original tests.
(() => {
  "use strict";
  setup({output: false, explicit_done: true});
  let valid = programs.length === nativeRows.length, read = 0;
  const names = [];
  function check(ok) {
    if (!ok) { valid = false; throw Error("Unexpected nested scroll operation"); }
  }
  programs.forEach((program, file) => {
    const frames = nativeRows[file];
    let frame = -1, access = 5, assertions = 4, writes = 0, selector = 0, title;
    const get = i => {
      check(frame >= 0 && access === i);
      return frames[frame][2 + access++];
    };
    const nodes = {
      ".middle": {
        getBoundingClientRect: () => ({get height() {return get(0);}}),
        get offsetHeight() {return get(1);},
        get clientHeight() {return get(2);}
      },
      ".leaf": {
        getBoundingClientRect: () => ({
          get height() {return get(3);},
          get width() {return get(4);}
        })
      },
      ".overflow": {style: {set width(value) {
        check(access === 5 && assertions === 4 && ++frame < frames.length);
        const [reset, width] = frames[frame];
        check(writes === 12 * reset && value === width + "px");
        access = assertions = writes = 0;
      }}}
    };
    const doc = {
      querySelector(key) {
        check(key === [".middle", ".leaf", ".overflow"][selector++]);
        return nodes[key];
      },
      querySelectorAll(key) {
        check(key === ".root, .subgrid" && selector === 0 && !writes);
        return Array.from({length: 4}, (_, i) => ({style: {
          set border(v) {check(writes++ === i*3 && v === "0");},
          set padding(v) {check(writes++ === i*3+1 && v === "0");},
          set rowGap(v) {check(writes++ === i*3+2 && v === "normal");}
        }}));
      }
    };
    program(doc, (fn, description) => {
      const before = frame;
      title = description;
      selector = 0;
      fn();
      check(frame > before && selector === 3 && access === 5 && assertions === 4 && !writes);
    }, (actual, expected) => {
      check(access === [1, 3, 4, 5][assertions++]);
      const name = file + ":" + frame + ":" + assertions + " " + title;
      names.push(name);
      ++read;
      test(() => assert_equals(actual, expected), name);
    });
    check(frame + 1 === frames.length);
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
