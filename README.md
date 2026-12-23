# StepMania 6

[![Windows x64 build](https://github.com/chihduo/stepmania/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/chihduo/stepmania/actions/workflows/ci.yml)

StepMania 6 is a rhythm game for playing and practicing dance charts with a keyboard or dance pad. Press the matching direction as each scrolling arrow reaches the target row. This independent community fork of [StepMania 5.1](https://github.com/stepmania/stepmania) adds live playback-speed controls, single-player recording and replay, a life-history graph, and a 3D dancer that demonstrates the selected chart.

The default **Chiikawa** interface has cream and pastel menus, character illustrations, and an animated title screen.

**Windows x64** · [Download the portable ZIP](https://github.com/chihduo/stepmania/releases/latest/download/StepMania-6.0-windows-x64-portable.zip) · [Get the updater for an existing installation](https://github.com/chihduo/stepmania/releases/latest/download/Update-StepMania.exe) · [Release notes](https://github.com/chihduo/stepmania/releases/latest)

![StepMania 6 title menu with Game Start selected, Upload Statistics directly below it, and the dancing trio on the right.](Docs/theme-preview/chiikawa/native/title.png)

## Table of contents

- [Features](#features)
- [Install on Windows x64](#install-on-windows-x64)
- [Playback controls](#playback-controls)
  - [Open the modifier menus](#open-the-modifier-menus)
- [Online play statistics](#online-play-statistics)
- [Watch the dancer](#watch-the-dancer)
- [Convert a chart for pad play](#convert-a-chart-for-pad-play)
  - [Adjust density and music rate](#adjust-density-and-music-rate)
  - [Read a converted chart name](#read-a-converted-chart-name)
  - [Keep or delete a version](#keep-or-delete-a-version)
- [Hear your steps](#hear-your-steps)
- [Record and replay](#record-and-replay)
- [Review your performance](#review-your-performance)
  - [Tap timing](#tap-timing)
  - [Play counts and scores](#play-counts-and-scores)
  - [Life history](#life-history)
- [Appearance and backgrounds](#appearance-and-backgrounds)
- [Update a portable installation](#update-a-portable-installation)
- [Build from source](#build-from-source)
- [Documentation and credits](#documentation-and-credits)

## Features

- **Convert charts for pad play.** Choose a four-arrow keyboard or pad chart, set limits on how often you step, and save versions for different practice speeds. The 3D dancer can demonstrate each version.
- **Adjust the tempo while playing.** Slow down a difficult passage or speed up a familiar chart while notes, music, and standard song videos stay synchronized.
- **Check your [tap timing](#tap-timing).** See how many milliseconds early or late you stepped, both above the arrow and beside the judgment.
- **Record and review a performance.** Watch single-player recordings with their original judgments, score, combo, life history, and speed changes.
- **Publish your play statistics.** Upload records and banner thumbnails from the title menu to a GitHub Pages dashboard.
- **Track your life meter.** Follow the live graph during a song and inspect the complete history on the results screen.
- **Update your portable copy.** Preview the download size and file changes, install a release, or restore your previous build. Your songs, scores and converted charts stay in place.
- **Browse without losing your place.** Changing the song-selection sort keeps the highlighted song selected when it is available in the new sort.

## Install on Windows x64

Already playing? See [Update a portable installation](#update-a-portable-installation) to keep your songs, scores and settings.

1. Download the [latest Windows x64 portable ZIP](https://github.com/chihduo/stepmania/releases/latest/download/StepMania-6.0-windows-x64-portable.zip). No GitHub account or installer is needed.
2. Extract the portable ZIP and launch **`StepMania/Program/StepMania.exe`**. Keep the entire extracted folder together, including `Portable.ini`, which keeps settings and profiles inside this installation.
3. Add song packs under **`StepMania/Songs/`**, using the structure `Songs/<pack>/<song>/`. Restart the game after adding songs.
4. Open **Options** to configure your keyboard or dance pad, then choose **Game Start**, a song, and a difficulty.

If a song has only Pump charts and is missing in Dance mode, turn on **Options → Advanced Options → Autogen Steps**. StepMania can then generate a Dance chart from the existing steps.

The Windows build and updater are unsigned. For checksums and release notes, see the [latest release](https://github.com/chihduo/stepmania/releases/latest).

## Playback controls

During a song, hold either **Shift** key and press an arrow:

| Shortcut | Action |
| --- | --- |
| **Shift + Up** or **Shift + Right** | Increase speed by **0.1x** |
| **Shift + Down** or **Shift + Left** | Decrease speed by **0.1x** |
| **Shift + Up + Down** or **Shift + Left + Right** | Reset speed to **1.0x** |

The range is **0.2x–3.0x**. Each new press adjusts speed once; holding a key does not repeat it. The latest speed remains at the bottom-left after the first adjustment. Notes, music, and standard song videos follow the same song clock.

Changes affect the **current play only**. Your original settings return when the play ends or restarts. Plays with adjusted speed follow the usual scoring, saving, and eligibility rules. Arrows used with Shift adjust speed without triggering notes, and ordinary arrows remain note inputs.

![Gameplay demonstration of speed adjustments, reset shortcuts, and the updating life-history graph.](Docs/media/live-speed-demo.gif)

[Watch the 40-second gameplay video](Docs/media/live-speed-demo.mp4). These controls apply during active local gameplay. See the [playback guide](Docs/LiveGameplayRate.md) for supported modes, scrolling modifiers, and details about custom song scripts.

On **song selection**, press **Left + Right** to cycle the available sort orders while keeping your highlighted song selected.

Press **Page Down** to select the first song below the visible rows, or **Page Up** for the first song above them. For example, if songs 10–16 are visible, Page Down selects 17 and Page Up selects 9. Each keypress moves once, skipping group headings, Random, and Roulette. The wheel wraps at either end; if every song in the open list is already visible, the selection stays put.

### Open the modifier menus

After choosing a chart, press **Start** (**Enter** on the keyboard) again at the options prompt.

- **Select Modifiers** controls each player's display. Turn on **Protiming** here for [tap timing](#tap-timing). StepMania remembers this setting separately for P1 and P2.
- **Song Modifiers** comes next and controls the song's **Rate**, [Assist sounds](#hear-your-steps) and [Save Replays](#record-and-replay). If this screen is hidden, go to **Options → Display Options → UI Options → Show Song Options** on the title menu and choose **Show**.

## Online play statistics

Choose **Upload Statistics** on the title menu to send new play records and banner
thumbnails to your [online dashboard](https://github.com/chihduo/stepmania-dashboard).
GitHub Actions calculates the statistics and updates GitHub Pages. Uploads are
manual, and Windows stores the connection token in Credential Manager.

On a fresh installation, uploads are disabled. Follow the [dashboard setup guide](Docs/DashboardUpload.md) to connect your repository and preserve your existing history. Once configured, choose **Upload / Retry** to send your records or **Open Dashboard** to view them.

![Upload Statistics before setup, with Upload / Retry highlighted above Set GitHub Token, Open Dashboard, Open Build Log, and Back.](Docs/theme-preview/chiikawa/native/dashboard-upload.png)

## Watch the dancer

On the song wheel, highlight a song. In Dance mode, tap **Up twice** for an easier chart or **Down twice** for a harder one. Press **D** to watch. If **D** is mapped to a game control, use **Shift+F10**, as shown on the wheel. Playback starts one second before the first step.

By default, the dancer appears centered above the scrolling arrows. Press **L** or click **Show side by side** to put the arrows on the left and the dancer on the right. You can switch layouts while playing or paused. StepMania remembers your choice for the next demo.

The arrows use your selected note skin. Hit flashes, judgments and combo mark the demonstrated steps. The dancer’s shoes and pad panels show where each foot lands. Footnotes plans the footwork at your selected music rate, choosing which foot to use and where to land on each panel to reduce the number of fast beats. When a move exceeds the speed limit, the upper-left corner shows the foot, panel and beat. Both views follow the same chart clock through holds, stops and tempo changes. Watching the demo leaves your stage and scores alone.

Dance Single, Dance Double, Pump Single and Pump Double are supported. When two players are joined, the demo follows the difficulty selected by the player who joined first.

| Control | Action |
| --- | --- |
| Start or Space | Pause, resume, or replay after the dancer returns to center |
| Left / Right | Go back or forward 10 seconds of playback, including while paused |
| J or Up | Jump to one second before the busiest four seconds of the chart |
| Shift+P or Down | Open the pad conversion settings for this Dance Single chart |
| L, the pad’s Select button, or the layout button in the upper right | Switch between side by side and dancer above arrows |
| Drag on the dancer with the left mouse button | Rotate around the pad |
| Mouse wheel over the dancer | Zoom the dancer in or out |
| Home | Restore the rear 45-degree view |
| Esc or the pad’s Back button | Return to the same song and difficulty |

Both views below show **Springtime** paused at **0:07**. Press **L** while paused to compare the same step in each layout.

| Dancer above arrows (default) | Side by side |
| --- | --- |
| ![Springtime paused with the dancer centered above the four receptors](Docs/media/footnotes-dancer-stacked.png) | ![The same step paused with the note field on the left and the dancer on the right](Docs/media/footnotes-dancer.png) |

<a id="convert-a-keyboard-chart-for-a-pad"></a>

## Convert a chart for pad play

Highlight a four-arrow **Dance Single** chart on the song wheel. You can start from a keyboard chart, a pad chart or an existing conversion.

1. Press **Shift+P** or hold **Select** and press **Down** on the pad. The panel shows the source, current music rate, press limits and proposed chart name.
2. Use **Up / Down** to choose **S** (sustained) or **B** (burst), then **Left / Right** to adjust the number from 1 to 10. The limits and name update as you go.
3. Press **Enter / Start** on either number or **Generate & preview**. After verification, the dancer and scrolling arrows play automatically. Choose **Generate only** to stay on the wheel, or **Esc / Back** to discard your adjustments.
4. In the preview, press **J** or **Up** to check the busiest passage. **Space / Start** pauses and **Left / Right** skips 10 seconds at the current playback rate. Press **Shift+P** or **Down** to try different limits, or **Esc / Back** to return with the generated Edit selected. Press **Enter / Start** on the wheel to play it.

The preview shows the meter, peak press counts for one and four seconds, the fraction of source rows kept and the fast-beat result. The peak shortcut chooses the earliest tied four-second passage and gives you a one-second lead-in where possible. Watching a preview uses no stage and records no play, score or replay.

| Adjust the limits on the wheel | Preview the busiest passage |
| --- | --- |
| ![Pad settings showing S3 B5 for God Knows KB Edit 13 at normal speed](Docs/media/pad-settings.png) | ![The dancer and arrows paused just before the four-second peak, with 232 of 838 rows kept and zero fast beats](Docs/media/pad-preview.png) |

For **quick conversion**, press **P** or **Select+Up** on the source chart to generate without opening the panel or preview. If P is mapped to a game control, use **Ctrl+Shift+P**. During conversion the wheel shows an estimated percentage. Use the quick shortcut again or browse to another chart to cancel. On a generated Edit, **P** returns to its source and **D** opens the dancer.

The converter keeps the song and beat timings, tries alternative panels, simplifies chords, and thins dense passages when needed. It can turn a lift into a tap or a roll into a hold of the same duration. Before offering a version, StepMania checks that its **Minimal effort** dancer can hit every remaining note, sustain every hold, avoid mines and finish with **zero fast beats** at the selected music rate. If the search cannot meet those conditions, the wheel reports that outcome.

### Adjust density and music rate

**Options → Advanced Options** sets the starting values for each game. **Pad sustained presses/sec** defaults to **4** and **Pad burst presses/sec** defaults to **6**. When you generate from the wheel, your chosen limits apply to subsequent quick conversions in the same game. Your saved defaults stay unchanged.

| Setting | Limit | When to lower it |
| --- | --- | --- |
| **S** | At most `4 × S` presses in any four seconds. The same foot or panel gets at least `1 / S` seconds between strikes. | Long streams or repeated hits on one panel feel tiring. |
| **B** | At most `B` presses in any one second. Consecutive step rows are at least `1 / B` seconds apart. | Short bursts or consecutive steps feel too fast. |

Both limits apply at once. The four-second press cap is `4 × min(S, B)`. At **S4 B6**, that means at most 16 presses in four seconds and 6 in one second. A jump counts as one row and two presses. A hold counts once when it starts. The converter can keep fewer presses to satisfy the timing and movement checks. Try **S3 B5** for a gentler version, then preview the peak to judge how it feels.

To set the playback speed before a song, [open the modifier menus](#open-the-modifier-menus) and choose **Song Modifiers → Rate**.

At **1.25×**, two steps that are 250 ms apart at normal speed (**1.00×**) arrive 200 ms apart. The converter may keep fewer steps at the faster rate to meet the same limits.

### Read a converted chart name

The tag starts with the source difficulty or Edit description. On the “God Knows...” wheel, `KB Edit - S4 B6` is the keyboard conversion at normal speed. `S4` allows up to four panel presses per second averaged over four seconds. `B6` allows up to six in any one second. The **6** in the box to the right is the converted chart’s meter.

![Song wheel with the converted Hard chart selected at meter 5, the converted KB Edit at meter 6, and the illustration to the left of the chart list.](Docs/media/converted-chart-names.png)

The pad conversion reads `Hard - S3 B5 1.25x`. Rates above or below normal always appear. To show `1.00x` at normal speed too, turn on **Options → Advanced Options → Show 1.00x on converted charts**. The setting also applies to previously saved versions.

### Keep or delete a version

StepMania saves each version in `Save/PadCharts/`. With the matching source chart installed, your versions reappear as **Edit** charts on the song wheel after a restart.

Press **Shift+P** on a generated Edit to start with that version’s limits. Changing the limits generates another version from the original chart, so previously removed notes can return. Choosing the same source, limits and rate reuses the same version and its score and replay identity. Each distinct version has its own scores and replays.

If you change **Rate** before playing a saved version, StepMania finds or creates a version for that rate using the chart’s saved limits. During gameplay, **Shift + arrow** plays the same chart at the new tempo.

To remove a version, highlight its **Edit** on the song wheel, press **Ctrl+Delete**, and confirm the chart name. The wheel returns to the source chart and keeps the other versions. **Delete** by itself also works when it is free of game bindings. Scores and replay recordings keep their chart identity.

For conversions made by older builds, select the source and press **P** once with the original rate and limits to save the cached version.

## Hear your steps

In **Song Modifiers → Assist**, use Left/Right to highlight a sound and Start
(Enter on the keyboard) to toggle it. You can select any combination:

- **Clap** sounds when a chart step is due.
- **Metronome** marks the song’s beat.
- **Step Click** plays a short, distinct click each time you press a panel or its
  mapped key, even between arrows. Holding or releasing a panel makes no extra
  clicks. It is off by default and does not change scoring or require recording.

To compare when you *should* step with when you *did* step, enable both **Clap**
and **Step Click**. Leave all three unselected for silence from Assist.

## Record and replay

To record a regular single-player song, set **Save Replays → On** in **Song Modifiers**, then play normally. Recording is off by default and supports either P1 or P2, with only one player joined. The **Recording replay** message confirms that a recording is underway.

- On the **results screen**, press **F10** to watch the play you just recorded.
- On **song selection**, highlight the same song and chart, then press **F10** to browse recordings. Use Up/Down to choose one and Enter/Start to watch.

During playback:

| Control | Action |
| --- | --- |
| **Space** or **Start** | Pause or resume |
| **R** | Restart from the beginning |
| **Esc** or **Back** | Return to results or the replay browser |

The replay applies recorded judgments and speed changes automatically. Watching it does not add scores or play counts. Completed and failed plays can be watched from the results screen. Aborted recordings are available in the song-selection browser.

![Replay playback showing recorded notes, judgments, score, and life history.](Docs/media/replay.png)

Recordings are stored in **`Save/Replays/`** and require the matching installed song, chart, and media. They replay inside the game using those installed assets. Courses, multiplayer, attacks, keysound charts, and calibration are outside the supported recording modes. See the [recording and replay guide](Docs/SinglePlayerReplays.md) for the full requirements and file details.

## Review your performance

### Tap timing

Turn on [**Select Modifiers → Protiming**](#open-the-modifier-menus) to see each tap's offset above its lane and beside the judgment. **Blue** means early, **orange** means late, and **white** means on time. In the example below, the orange **9 ms** means the tap landed 9 milliseconds late. Misses have no timing number.

![The four lane offsets and the latest tap, 9 ms late, beside FLAWLESS!!](Docs/theme-preview/chiikawa/native/gameplay-timing.png)

On the results screen, **ACCURACY** measures timing separately from your score. StepMania subtracts the average absolute timing error in milliseconds from 100, with a minimum of 0%. Early and late taps don't cancel out: one tap 10 ms early and one 10 ms late give **90.0%** accuracy. Misses are excluded.

### Play counts and scores

A play counts when you reach the end of the chart, even if you receive a failing grade there. Backing out or failing before the end adds no play or upload record. If recording was on, you can still [watch an aborted play](#record-and-replay).

The song wheel shows the score percentage for the top-ranked play on the selected chart. By default, StepMania ranks plays by **points**, so a higher percentage with fewer points can leave the wheel unchanged. The wheel uses your profile's scores if you have a persistent profile, otherwise the machine's scores.

### Life history

The **life-history graph** appears at the bottom-left during single-player gameplay and on the results screen. It updates as life changes and keeps the entire elapsed play in view, showing where life dropped or recovered. Its time axis follows elapsed play time even when you adjust speed.

![Evaluation screen with judgments, score, combo, and the completed life-history graph.](Docs/media/evaluation.png)

The graph supports P1-only and P2-only play. See the [life-history guide](Docs/LifeHistoryGraph.md) for layout settings and supported modes.

## Appearance and backgrounds

Songs use their own background images and videos. When no background artwork is available, a silent dancing-trio movie supplies the background; **Static Background** uses its still poster. Backgrounds play beneath the notes and gameplay information.

Use **Options → Theme Options → Fancy UI Background** to enable or disable title and menu motion. For artwork, colors, layout, and other appearance settings, see the [Chiikawa customization guide](Themes/chiikawa/README.md).

## Update a portable installation

1. Close StepMania. Open the folder containing `Portable.ini` and the `Program` folder.
2. Double-click **Update StepMania.exe**. If your copy predates the updater, [download Update-StepMania.exe](https://github.com/chihduo/stepmania/releases/latest/download/Update-StepMania.exe) once, place it beside `Portable.ini` and run it there.
3. Review the installed and available builds, changed file count and download size. Choose **Yes** to install. Wait for the success message before starting the game.

The updater downloads a smaller patch when one covers all the changes. Your first update may need the full ZIP and may flag files from an older build as possible local edits. Review the warning before replacing any customized files. Songs, settings, profiles, recordings, converted charts, screenshots and video backups stay in place.

**To undo an update**, close the game and choose **Restore previous build** in the updater. Keep the `.stepmania-updater` folder for recovery. If an update is interrupted, run the updater again before playing. See [Windows updates and recovery](Docs/WindowsPortablePipeline.md#for-players) for details.

## Build from source

```sh
git clone --branch main https://github.com/chihduo/stepmania.git
cd stepmania
```

For the Windows portable build, install Visual Studio 2022 with C++ tools, CMake, Git, PowerShell 7 and Go 1.26.x. Run the pipeline from the repository root.

```powershell
pwsh -File ci/Invoke-WindowsPortablePipeline.ps1
```

The pipeline builds an x64 Release executable and checks the portable layout, Windows version metadata, video thumbnail decoding, Lua export and default theme. It tests and bundles the standalone updater and writes the ZIP, checksum and build manifest to `out/`. See the [Windows build guide](Docs/WindowsPortablePipeline.md) for details. For Linux and macOS source builds, see the [CMake guide](Build/README.md) and [build/install notes](Build/INSTALL.md).

## Documentation and credits

- [Live playback controls](Docs/LiveGameplayRate.md)
- [Single-player recording and replay](Docs/SinglePlayerReplays.md)
- [Life-history graph](Docs/LifeHistoryGraph.md)
- [Appearance and customization](Themes/chiikawa/README.md)
- [Screenshots, videos, and capture details](Docs/media/README.md)
- [Development progress and verification](PROGRESS.md)

StepMania 6 builds on the work of the StepMania team, the sm-ssc contributors, and the theme and noteskin authors. Chiikawa illustrations and movies are AI-generated fan artwork. Theme development sources are maintained separately; see the [branch workflow](Docs/ChiikawaDevelopment.md).

See the [project license notices](Docs/Licenses.txt) and [third-party notices](Docs/license-ext). Included songs and libraries retain their respective licensing terms.
