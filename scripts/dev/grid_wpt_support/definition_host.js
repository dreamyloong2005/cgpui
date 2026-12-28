// Execute the original test() boundaries, including the first-failure
// short circuit in testing-utils. No expected values enter nativeRows.
(() => {
  "use strict";
  setup({output: false, explicit_done: true});
  let valid = nativeRows.length === programs.length, read = 0;
  const names = [];
  function verify(condition) {
    if (!condition) {
      valid = false;
      throw Error("inconsistent implicit-track access");
    }
  }
  add_completion_callback((tests, status) => {
    const failures = [];
    tests.forEach((t, i) => {
      if (t.name !== names[i] || ![0, 1].includes(t.status)) valid = false;
      if (t.status === 1) failures.push([i, t.message]);
    });
    document.body.textContent = JSON.stringify({
      count: tests.length, failures, read, status: valid ? status.status : -1
    });
  });
  programs.forEach((program, file) => {
    const rows = nativeRows[file];
    let i = 0, access = 0, geometry = false, started = false, ended = false;
    const doc = {
      fonts: {ready: {then: fn => fn()}},
      getElementById(id) {
        verify(started && !ended && i < rows.length && !access && rows[i][0] === id);
        ++read;
        const [, cols, tracks, a, b, rects] = rows[i];
        if (geometry) {
          verify(rects !== null);
          const children = [];
          for (let k = 4; k < rects.length; k += 4) {
            const get = j => {
              verify(access++ === 1 + (k / 4 - 1) * 3 + j);
              return Math.round(rects[k + [2, 1, 3][j]]);
            };
            children.push({get offsetWidth() {return get(0);},
                           get offsetTop() {return get(1);},
                           get offsetHeight() {return get(2);}});
          }
          return {get childElementCount() {verify(!access++); return children.length;}, children};
        }
        return {style: {
          set gridTemplateColumns(v) {verify(!access++ && v === cols);},
          set gridTemplateRows(v) {verify(access++ === 1 && v === tracks);}
        }, get gridTemplateColumns() {verify(access++ === 2); return a;},
           get gridTemplateRows() {verify(access++ === 3); return b;}};
      }
    };
    const register = (fn, description) => {
      verify(i < rows.length);
      const name = file + ":" + names.length + " " + description;
      names.push(name);
      const rects = rows[i][5];
      test(() => {
        fn();
        verify(access === (geometry ? 1 + 3 * (rects.length / 4 - 1) : 4));
      }, name);
      if (geometry || !rects) { ++i; geometry = false; }
      else geometry = true;
      access = 0;
    };
    program(doc, helpers(doc, node => node, register), register,
            opts => { verify(!started && opts.explicit_done); started = true; },
            () => { verify(!ended && !geometry && i === rows.length); ended = true; });
    verify(ended);
  });
  done();
})();
