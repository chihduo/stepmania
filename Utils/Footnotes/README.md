# Building the Footnotes dancer data

StepMania ships the generated dancer in `Data/Footnotes/dancer.js`. Building or running the game uses the bundled data and the embedded QuickJS interpreter. Node and the Footnotes checkout are only needed to regenerate the JavaScript.

Install the locked dependencies in Footnotes revision `21da50c` with `npm ci`. Run the following commands from the StepMania root. [Footnotes source revision](https://github.com/chihduo/footnotes/tree/21da50c7e05e605a2b10ecdcb7aabae2b4c29433)

```sh
node Utils/Footnotes/build.mjs ../stepmania-dance-bot
node --test Utils/Footnotes/test.mjs
```

Each StepMania check builds a fresh movement graph. The build hooks skip the editor’s incremental edge and path caches. The planner shares identical edge scores within a check, comparing every component when totals tie.

The adapter uses Footnotes’ default **Minimal effort** style and move preferences. StepMania sends the chart’s note rows, timing conversions and music rate. Footnotes chooses foot assignments and landing positions together, then uses those landings to animate the model and report fast beats. The renderer takes indexed geometry once and receives the model’s world transforms and contact colors at each sampled music position.

Full songs can require millions of comparisons between candidate landings. `FootnotesLandings.cpp` runs that inner loop in native code. Footnotes generates the legal moves, supplies their costs and reconstructs the winning route. The bundle keeps the upstream JavaScript implementation for hosts without the native function. When updating the source pin, check both implementations against upstream’s `FastStepPlanner.ts`.

Footnotes and Three.js are distributed under the MIT license. The head and hands are adapted from the CC0 MakeHuman base mesh. The embedded interpreter is QuickJS-ng v0.18.0, built from its four core C files. [Footnotes](https://github.com/chihduo/footnotes) · [Three.js](https://github.com/mrdoob/three.js) · [MakeHuman asset license](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/LICENSE.ASSETS.md) · [QuickJS-ng source](https://github.com/quickjs-ng/quickjs/tree/d7215b0ad3fc2c562e8317fd9bca058fd4863804)

## Movement planning and pad repair

`movementPlanner.js` exposes two headless functions. `planMovement` supplies the same Footnotes parity, landings and timing to the renderer and the converter. `checkMovement` runs the default Minimal effort dancer and reports fast beats, unplayed note heads, broken holds and contacted mines. Hold coverage follows both shoes continuously through each tail, including a grounded heel or toe during a pivot. Only strikes and sustained holds can be certified. Native beat/time callbacks supply chart-specific BPM changes, freezes, delays, warps and global offset at the selected rate.

`padConverter.js` accepts a four-column chart, those two time conversions, and repair options. StepMania passes `countOriginalFast: false` so charts that already exceed the timing or panel limits go directly to rhythm repair. Other callers receive the original fast-step count by default. An eligible source still gets a full movement check, including the repeat rate for each foot. For a repair it keeps rhythmic anchors, considers nearby legal placements and expands the search to the whole chart if needed. The bounded beam ranks candidates by edit cost and travel. A final check runs the ordinary dancer over the whole result. Some charts can have a playable arrangement beyond the search budget. The optional `onProgress(fraction)` callback reports estimated completion from 0 to 1. It advances with chart rows during source verification, placement searches and candidate checks. Early success skips the remaining repair passes.

`padDensity.js` measures press frequency using elapsed chart time divided by music rate. For a sustained limit S and a burst limit B, at most 4S panel strikes may fall in any four-second window and at most B in any one-second window. Distinct rows must be at least 1/B seconds apart. Repeat strikes of the same foot or panel must be at least 1/S seconds apart. Windows include the ending event and exclude events exactly one window earlier. Jumps and brackets spend one strike per panel. A bracket lands its foot once. Holds spend one strike at the head. Mines, fake notes, warped rows and passive keysounds do not consume capacity.

When thinning a chart, the converter first reserves required notes, then favors the main pulse and accented jumps. `padVerification.js` checks both movement and density over the complete result using the actual feet assigned by Minimal effort. If that route repeats a foot too quickly, the converter can thin the conflicting rows and verify again. A final fallback spaces all rows for the slower repeat rate.

`padRules.js` defines the default proposals, the cost of an edit and the mine-removal policy. A proposal is an array of `{note, col}` pairs for one row. Omitting a note proposes dropping it. Notes carry their source identity and hold duration. A rule receives the row with its beat, notes, accent, anchor and blocked lanes, and a context with columns, rate, panel distances and timing. The converter enforces protected notes, unique panels, row anchors and the final movement check for custom rules too. The following policy keeps every rhythmic row while permitting lane changes.

```js
import { convertPad } from "./padConverter"
import { defaultPadRules, scorePadEdit } from "./padRules"

function keepEveryRow(row, context) {
  return defaultPadRules.flatMap(rule => rule(row, context))
    .filter(proposal => proposal.length > 0)
}

const result = convertPad(chart, secondsFromBeat, beatFromSeconds, {
  rules: [keepEveryRow],
  limits: {sustained: 4, burst: 6},
  score: scorePadEdit,
  removeMine: () => false
})
```

The returned `assignment` maps each source note to a column or `-1` for removal. `normalized` lists retained lifts and rolls that become taps and holds. The result also contains row counts. To ship a different default policy, change the rule composition and rebuild the bundle using the command above.

`FootnotesEngine` takes the game-thread snapshot and runs a cancellable worker. `PadChartConversion` applies the proposed edits to a copy of native `NoteData`, preserves keysounds and attacks, and submits that exact chart to `checkPadChart` before caching it. Publishing a chart writes its verified edits and source fingerprint to `Save/PadCharts/`. The song loader reapplies them to matching source notes and timing, including when the calculation cache is empty. Cache keys cover the source, timing, music rate, both press limits, offset, bundled rules and native format. The game displays the verified one- and four-second peaks. StepMania gives each version a separate chart identity for scores and recordings.

The Unix headless engine check compares the native and JavaScript planners’ poses and warnings, and exercises keysound playback, split timing, conversion, score identity, cache invalidation, save restoration, deletion and cancellation. Run `python3 src/tests/run_gameplay_rate_engine.py <cmake-build-directory> src/tests/test_footnotes.cpp` against an existing Unix Makefiles build with `CMAKE_EXPORT_COMPILE_COMMANDS=ON`.
