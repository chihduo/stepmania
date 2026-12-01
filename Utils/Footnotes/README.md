# Building the Footnotes dancer data

StepMania ships the generated dancer in `Data/Footnotes/dancer.js`. Building or running the game uses the bundled data and the embedded QuickJS interpreter. Node and the Footnotes checkout are only needed to regenerate the JavaScript.

Install the locked dependencies in Footnotes revision `21da50c` with `npm ci`. Run the following commands from the StepMania root. [Footnotes source revision](https://github.com/chihduo/footnotes/tree/21da50c7e05e605a2b10ecdcb7aabae2b4c29433)

```sh
node Utils/Footnotes/build.mjs ../stepmania-dance-bot
node --test Utils/Footnotes/test.mjs
```

The adapter uses Footnotes’ default **Minimal effort** style and move preferences. StepMania sends the chart’s note rows, timing conversions and music rate. Footnotes chooses foot assignments and landing positions together, then uses those landings to animate the model and report fast beats. The renderer takes indexed geometry once and receives the model’s world transforms and contact colors at each sampled music position.

Full songs can require millions of comparisons between candidate landings. `FootnotesLandings.cpp` runs that inner loop in native code. Footnotes generates the legal moves, supplies their costs and reconstructs the winning route. The bundle keeps the upstream JavaScript implementation for hosts without the native function. When updating the source pin, check both implementations against upstream’s `FastStepPlanner.ts`.

Footnotes and Three.js are distributed under the MIT license. The head and hands are adapted from the CC0 MakeHuman base mesh. The embedded interpreter is QuickJS-ng v0.18.0, built from its four core C files. [Footnotes](https://github.com/chihduo/footnotes) · [Three.js](https://github.com/mrdoob/three.js) · [MakeHuman asset license](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/LICENSE.ASSETS.md) · [QuickJS-ng source](https://github.com/quickjs-ng/quickjs/tree/d7215b0ad3fc2c562e8317fd9bca058fd4863804)

The Unix headless engine check compares the native and JavaScript planners’ poses and warnings, and exercises keysound playback, split timing and cancellation. Run `python3 src/tests/run_gameplay_rate_engine.py <cmake-build-directory> src/tests/test_footnotes.cpp` against an existing Unix Makefiles build with `CMAKE_EXPORT_COMPILE_COMMANDS=ON`.
