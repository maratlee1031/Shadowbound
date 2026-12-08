# The first fight core (previous version, replaced)

**This is an earlier version of Shadowbound's fight rules. The game does not use it.** It was
written from 25 to 30 November 2026, while the game was still the browser prototype
(`prototype/move_tester/`, data in `data/moves.json`). The fights it gave were not good enough, so
the rules were written again, a different way, in `src/fight/`. It is kept here only to show how
the project got to its current design.

## What it was

- `combat/`: plain C++17 classes for the move data and the hit rules: `MoveLibrary` (every move,
  reaction, guard, movement, style and weapon, read from `data/moves.json`), `MoveData`, `HitResolver`
  (hit or block), `GuardData`, `Controls` (the phone's buttons and tilt), `Energy` (the super meter)
  and others.
- `tests/`: their unit tests (46 tests). Run `build_tests.bat` in this folder to build and run them.

There was no fight in this code: no fighter, no frame step. The fight itself ran in JavaScript in the
browser page (`prototype/move_tester/play.js`), which copied these rules.

## Why it was replaced

- **The fights felt slow.** Moves were timed in seconds from motion-capture clips. Measured on
  30 November 2026, a basic blow took about 0.4 s to land and about 1 s in all, two to three times
  slower than in Mortal Kombat 1, the feel we were aiming for.
- **The rules were written twice.** Once here in C++ and once in the page's JavaScript, so the two
  could drift apart, and the C++ side could never be tested as a whole fight.
- **No place for a fighter's state.** Whether a fighter was attacking, hit, in the air or knocked
  down was worked out in the page's code, not kept in an object of its own.

## What changed in the new core (`src/fight/`)

- The whole fight runs in C++: `Fight` steps both fighters 60 times a second, and Unreal only shows
  the result.
- Moves use frame data (startup, active and recovery frames), the way fighting games count them, so
  they can be made fast and exact.
- Each `Fighter` is always in one `FighterState` object (State pattern: `NeutralState`,
  `AttackState`, `JuggleState`, ...), and controls come from an `InputSource` (Strategy pattern: a
  pad, the computer opponent, ...).
- One copy of the rules, tested as whole fights in `tests/` (`build_tests.bat` in the repository's
  top folder).
