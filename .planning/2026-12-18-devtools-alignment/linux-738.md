C5 Linux evidence

- `build/devtools/r5/c5-738/elf1/report.json` records two real ELF consumers running exit 0.
- Markdown is 1,558,024 B and notebook is 1,625,584 B. Both retain 9 / 21 members and match the **round 730** executable and GNU map hashes in `c5-729/final-links-linux.json`. The earlier `c5-729/links-linux.json` measured 168 B more per executable.
- `editor_visible_break.o` and `editor_visible_fragment.o` occur once in the archive and are absent from both consumer maps.
- The later Arch WSL2 test attempt did start. In `build/devtools/r5/c5-738/suite-linux.log` Studio passed 10/10. Markdown did not run: GCC 16.2.1 rejected the default initializer of the nested `VisibleBreakProbe::Step::redo` in the enclosing class's constant array. The workspace command exited 1. The 738 probe on disk predated this build and was not used.
- Round 739 reproduces that compiler diagnostic in isolation, then initializes the flag explicitly in every step (`build/devtools/r5/c5-739/step-{red,green}.log`). Keep this failed attempt separate from later builds. ELF linking is not window acceptance.
