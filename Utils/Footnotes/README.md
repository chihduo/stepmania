# Building the Footnotes dancer data

StepMania ships the generated dancer in `Data/Footnotes/dancer.js`. Building or running the game uses the bundled data and the embedded QuickJS interpreter. Node and the Footnotes checkout are only needed to regenerate the JavaScript.

Install the locked dependencies in Footnotes revision `1c046b8` with `npm ci`. Run the following commands from the StepMania root. [Footnotes source revision](https://github.com/chihduo/footnotes/tree/1c046b870b0ee3ba0faab0254d1148d394fada2c)

```sh
node Utils/Footnotes/build.mjs ../stepmania-dance-bot
node --test Utils/Footnotes/test.mjs
```

The adapter runs the original parity solver, motion schedule, inverse kinematics and Three.js model. StepMania sends the selected chart’s note rows and timing conversions. The renderer takes indexed geometry once and receives the model’s world transforms, contact colors and fast-step warnings at each sampled music position.

Footnotes and Three.js are distributed under the MIT license. The head and hands are adapted from the CC0 MakeHuman base mesh. The embedded interpreter is QuickJS-ng v0.18.0, built from its four core C files. [Footnotes](https://github.com/chihduo/footnotes) · [Three.js](https://github.com/mrdoob/three.js) · [MakeHuman asset license](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/LICENSE.ASSETS.md) · [QuickJS-ng source](https://github.com/quickjs-ng/quickjs/tree/d7215b0ad3fc2c562e8317fd9bca058fd4863804)

The Unix headless engine check also exercises keysound playback, split timing and cancellation. Run `python3 src/tests/run_gameplay_rate_engine.py <cmake-build-directory> src/tests/test_footnotes.cpp` against an existing Unix Makefiles build with `CMAKE_EXPORT_COMPILE_COMMANDS=ON`.
