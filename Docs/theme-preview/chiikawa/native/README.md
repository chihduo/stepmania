# Native Chiikawa theme captures

These are actual StepMania screens showing the [finished Chiikawa theme](../README.md). The title and movie-background gameplay images were refreshed on **2026-11-09**, alongside the repository's evaluation, replay and gameplay video captures. The song selection capture was refreshed on 2026-12-13. The original 4:3 examples date from 2026-11-08. All use isolated synthetic charts, software OpenGL and null audio on Linux. The inherited engine version string still identifies the existing StepMania 5.1 debug build.

![Title menu with Chiikawa, Hachiware and Usagi dancing on three transparent cartoon pads](title.png)

The title illustration loops on the right of the original menu. [View the transparent looping GIF](../../../media/title-dance.gif) or the [4:3 native title capture](title-4x3.png). **Fancy UI Background → Off** freezes the dancers in a neutral pose. The 4:3 capture is from the title-animation verification on 2026-11-08.

![Upload Statistics with Upload / Retry selected in large pink text](dashboard-upload.png)

This capture shows the updated Chiikawa theme running on Windows build 23.1
under Wine. The focused action uses the title menu’s larger pink text. The
setup message reflects the capture’s offline configuration.

![Profile editor with the profile name and dark labels on cream](profile-edit.png)

The **2026-11-15** profile-editor capture uses an isolated Test Player profile.
Chiikawa recolors the inherited personal-settings editor and numeric keypad for
readability, adds the profile name, and preserves the existing input/save handlers.
Native verification covers 16:9/4:3, numeric confirmation/cancellation, boolean
changes and persistence after restarting. This is the **Edit** action under
**Options → Profiles**, rather than a play-history screen.

![Song selection with a saxophone illustration to the left of six chart rows and the P1 marker](selection.png)

![Dancing-trio movie beneath original notes, judgments, graph and the persistent 0.9x display](gameplay.png)

Gameplay uses the **silent dancing background movie**, with 45% background brightness and a background-free synthetic chart. This image shows 0.9x playback after a brief autoplay interruption produces a visible life-history dip. [Watch the 40-second control demonstration](../../../media/live-speed-demo.mp4) or [the full 30-second background movie](../../../../Themes/chiikawa/Movies/ddr-trio-loop.mp4).

![Four lane offsets and the current 9 ms late tap beside FLAWLESS!!](gameplay-timing.png)

The orange **9 ms** next to the judgment matches the latest tap above the left
receptor. The other lanes keep their own recent offsets. Normal and Lower note
positions share this label row below the score bar. The screenshot uses the
Timing Layers chart, autoplay and Pro Timing on the Linux StepMania 6.0 build.

![Chiikawa evaluation with the completed life graph and paired character decoration](../../../media/evaluation.png)

![Chiikawa replay applying the recorded speed and judgments over the dance movie](../../../media/replay.png)

The new 16:9 evaluation and replay images come from the same recorded play. [Capture setup, provenance and media hashes](../../../media/README.md).

![4:3 evaluation with a celebration beside the results and readable graph labels](evaluation-4x3.png)

![4:3 replay browser with the violin illustration](replay-browser-4x3.png)

The PNGs are unedited native captures. Random decorations differ on later visits outside the title menu. Original functional panels, fonts, arrows and judgments remain inherited. Windows x64, physical controller input and audible synchronization are not verified by these Linux captures.

[Install and customize the theme](../../../../Themes/chiikawa/README.md). Detailed native fixtures and logs remain under ignored `out/chiikawa-native/`, `out/chiikawa-pane-fix/`, `out/chiikawa-movie/`, `out/title-dance/` and `out/readme-chiikawa/` in the development workspaces. Original artwork, movie clips, prompts and assembly tools remain on the [development branch](../../../ChiikawaDevelopment.md).
