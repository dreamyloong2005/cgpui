// Shared facade for Grid-in-lanes and auto-repeat track/geometry getter programs.
(() => {
  "use strict";
  setup({output: false, explicit_done: true});
  const names = [];
  let checked = 0;
  let valid = programs.length === nativeRows.length, reads = 0;
  programs.forEach((program, file) => {
    const rows = nativeRows[file];
    let i = 0;
    function node(target) {
      let rects = 0;
      function read(property) {
        const row = rows[i];
        if (!row || row[0] !== target || row[1] !== property) {
          valid = false;
          throw Error("Unexpected native lane accessor");
        }
        ++reads;
        return row[2];
      }
      return {
        read,
        get offsetWidth() {return read("offsetWidth");},
        getBoundingClientRect() {
          // The reviewed program reads width from the first rectangle,
          // then height from a second call on exactly the same image.
          const index = rects++;
          const coordinate = axis => {
            if (index !== axis || rects !== axis + 1) {
              valid = false;
              throw Error("Unexpected rectangle read");
            }
            return read("rect-ratio")[axis];
          };
          return {get width() {return coordinate(0);}, get height() {return coordinate(1);}};
        }
      };
    }
    const doc = {querySelector: node, getElementById: id => node("#" + id)};
    function style({read}) {
      return {getPropertyValue: read,
              get gridTemplateRows() {return read("grid-template-rows");},
              get gridTemplateColumns() {return read("grid-template-columns");}};
    }
    program(doc, {getComputedStyle: style}, style, (fn, description) => {
      const name = file + ":" + i + " " + (description || "");
      names.push(name);
      const before = reads;
      test(fn, name);
      if (!rows[i] || reads !== before + (rows[i][1] === "rect-ratio" ? 2 : 1)) valid = false;
      else ++checked;
      ++i;
    });
    if (i !== rows.length) valid = false;
  });
  add_completion_callback((tests, status) => {
    const failures = [];
    tests.forEach((t, i) => {
      if (t.name !== names[i] || ![0, 1].includes(t.status)) valid = false;
      if (t.status === 1) failures.push([i, t.message]);
    });
    document.body.textContent = JSON.stringify({
      status: valid ? status.status : -1, count: tests.length, read: checked, failures
    });
  });
  done();
})();
