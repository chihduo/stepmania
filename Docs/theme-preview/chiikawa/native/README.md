# Native Chiikawa theme captures

These are actual StepMania screens showing the [finished Chiikawa theme](../README.md). The title and movie-background gameplay images were refreshed on **2026-11-09**, alongside the repository's evaluation, replay and gameplay video captures. The other selection and 4:3 examples below were captured on 2026-11-08. All use isolated synthetic charts, software OpenGL and null audio on Linux. The inherited engine version string still identifies the existing StepMania 5.1 debug build.

![Title menu with Chiikawa, Hachiware and Usagi dancing on three transparent cartoon pads](title.png)

The title illustration loops on the right of the original menu. [View the transparent looping GIF](../../../media/title-dance.gif) or the [4:3 native title capture](title-4x3.png). **Fancy UI Background → Off** freezes the dancers in a neutral pose. The 4:3 capture is from the title-animation verification on 2026-11-08.

![Upload Statistics with title-menu-sized options and a prominent blue progress headline](dashboard-upload.png)

The upload-screen capture was added on **2026-11-14** using StepMania 6.0 and an
isolated local export with controlled transfer latency. Options match the title
menu’s bold font and focus sizes. Status headlines use a shadow and distinct
progress, success, warning and error colors, with explanations beneath them.
Native checks cover widescreen and 4:3 layouts; no personal statistics were
uploaded for these captures.

![Profile editor with the profile name and dark labels on cream](profile-edit.png)

The **2026-11-15** profile-editor capture uses an isolated Test Player profile.
Chiikawa recolors the inherited personal-settings editor and numeric keypad for
readability, adds the profile name, and preserves the existing input/save handlers.
Native verification covers 16:9/4:3, numeric confirmation/cancellation, boolean
changes and persistence after restarting. This is the **Edit** action under
**Options → Profiles**, rather than a play-history screen.

![P1 song selection with a flute duet and the unused P2 difficulty pane hidden](selection.png)

![Dancing-trio movie beneath original notes, judgments, graph and the persistent 0.9x display](gameplay.png)

Gameplay uses the **silent dancing background movie**, with 45% background brightness and a background-free synthetic chart. This image shows 0.9x playback after a brief autoplay interruption produces a visible life-history dip. [Watch the 40-second control demonstration](../../../media/live-speed-demo.mp4) or [the full 30-second background movie](../../../../Themes/chiikawa/Movies/ddr-trio-loop.mp4).

![Per-lane timing labels separated from the score bar above the lowered receptor row](gameplay-timing.png)

The **2026-11-27** timing-layout capture shows the top receptor row another
12 theme pixels lower (18 screen pixels at 720p) and timing text 20% taller.
Long labels compress horizontally to retain an eight-theme-pixel gap between
lanes even during their size pulse. The labels remain clear of the score bar and
receptors. This applies to both Normal and Lower note positions in Chiikawa and
Classic; reverse-scroll anchors are unchanged.
This unedited native capture uses the synthetic Timing Layers chart, autoplay,
Pro Timing, and the existing Linux StepMania 6.0 executable.

![Chiikawa evaluation with the completed life graph and paired character decoration](../../../media/evaluation.png)

![Chiikawa replay applying the recorded speed and judgments over the dance movie](../../../media/replay.png)

The new 16:9 evaluation and replay images come from the same recorded play. [Capture setup, provenance and media hashes](../../../media/README.md).

![4:3 evaluation with a celebration beside the results and readable graph labels](evaluation-4x3.png)

![4:3 replay browser with the violin illustration](replay-browser-4x3.png)

The PNGs are unedited native captures. Random decorations differ on later visits outside the title menu. Original functional panels, fonts, arrows and judgments remain inherited. Windows x64, physical controller input and audible synchronization are not verified by these Linux captures.

[Install and customize the theme](../../../../Themes/chiikawa/README.md). Detailed native fixtures and logs remain under ignored `out/chiikawa-native/`, `out/chiikawa-pane-fix/`, `out/chiikawa-movie/`, `out/title-dance/` and `out/readme-chiikawa/` in the development workspaces. Original artwork, movie clips, prompts and assembly tools remain on the [development branch](../../../ChiikawaDevelopment.md).
