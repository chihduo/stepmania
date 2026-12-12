# StepMania 6

[![Windows x64 build](https://github.com/chihduo/stepmania/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/chihduo/stepmania/actions/workflows/ci.yml)

StepMania 6 is a rhythm game for playing and practicing dance charts with a keyboard or dance pad. Press the matching direction as each scrolling arrow reaches the target row. This independent community fork of [StepMania 5.1](https://github.com/stepmania/stepmania) adds live playback-speed controls, single-player recording and replay, a life-history graph, and a 3D dancer that demonstrates the selected chart.

The default **Chiikawa** interface has cream and pastel menus, character illustrations, and an animated title screen.

[Download for Windows x64](#install-on-windows-x64) · [Playback controls](#playback-controls) · [Watch the dancer](#watch-the-dancer) · [Convert a chart for pad play](#convert-a-chart-for-pad-play) · [Record and replay](#record-and-replay) · [Build from source](#build-from-source)

![StepMania 6 title menu with the default Chiikawa interface and dancing trio.](Docs/theme-preview/chiikawa/native/title.png)

## Features

- **Convert charts for pad play.** Choose a four-arrow keyboard or pad chart, set limits on how often you step, and save versions for different practice speeds. The 3D dancer can demonstrate each version.
- **Adjust the tempo while playing.** Slow down a difficult passage or speed up a familiar chart while notes, music, and standard song videos stay synchronized.
- **Record and review a performance.** Watch single-player recordings with their original judgments, score, combo, life history, and speed changes.
- **Publish your play statistics.** Upload records and banner thumbnails from the title menu to a GitHub Pages dashboard.
- **Track your life meter.** Follow the live graph during a song and inspect the complete history on the results screen.
- **Browse without losing your place.** Changing the song-selection sort keeps the highlighted song selected when it is available in the new sort.

## Install on Windows x64

If you already have `StepMania-6.0-windows-x64-portable.zip`, extract it and start at step 4. Existing players can follow [Update a portable installation](#update-a-portable-installation) to keep their songs and profiles.

1. Open [Windows portable builds](https://github.com/chihduo/stepmania/actions/workflows/ci.yml?query=branch%3Amain) and select a successful **main** run with a downloadable artifact.
2. Download **StepMania-windows-x64-\<run\>.\<attempt\>** from its **Artifacts** section. GitHub may require you to sign in.
3. Extract the download, then extract the `StepMania-6.0-windows-x64-portable.zip` inside it. A `.sha256` checksum file is included.
4. Launch **`StepMania/Program/StepMania.exe`**. Keep the entire extracted folder together, including `Portable.ini`, which keeps settings and profiles inside this installation.
5. Add song packs under **`StepMania/Songs/`**, using the structure `Songs/<pack>/<song>/`. Restart the game after adding songs.
6. Open **Options** to configure your keyboard or dance pad, then choose **Game Start**, a song, and a difficulty.

Each build corresponds to the commit shown on its workflow run. Download artifacts are retained for 30 days. If none are available, use the [source-build instructions](#build-from-source); repository maintainers can also start a build with **Run workflow**.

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

## Online play statistics

Choose **Upload Statistics** on the title menu to send new play records and banner
thumbnails to your [online dashboard](https://github.com/chihduo/stepmania-dashboard).
GitHub Actions calculates the statistics and updates GitHub Pages. Uploads are
manual, and Windows stores the connection token in Credential Manager.
See [dashboard setup and history preservation](Docs/DashboardUpload.md).

## Watch the dancer

On the song wheel, highlight a song. In Dance mode, tap **Up twice** for an easier chart or **Down twice** for a harder one. Press **D** to watch. If **D** is mapped to a game control, use **Shift+F10**, as shown on the wheel. Playback starts one second before the first step.

By default, the dancer appears centered above the scrolling arrows. Press **L** or click **Show side by side** to put the arrows on the left and the dancer on the right. You can switch layouts while playing or paused. StepMania remembers your choice for the next demo.

The arrows use your selected note skin. Hit flashes, judgments and combo mark the demonstrated steps. The dancer’s shoes and pad panels show where each foot lands. Footnotes plans the footwork at your selected music rate, choosing which foot to use and where to land on each panel to reduce the number of fast beats. When a move exceeds the speed limit, the upper-left corner shows the foot, panel and beat. Both views follow the same chart clock through holds, stops and tempo changes. Watching the demo leaves your stage and scores alone.

Dance Single, Dance Double, Pump Single and Pump Double are supported. When two players are joined, the demo follows the difficulty selected by the player who joined first.

| Control | Action |
| --- | --- |
| Start or Space | Pause, resume, or replay after the dancer returns to center |
| L, the pad’s Select button, or the layout button in the upper right | Switch between side by side and dancer above arrows |
| Drag on the dancer with the left mouse button | Rotate around the pad |
| Mouse wheel over the dancer | Zoom the dancer in or out |
| Home | Restore the rear 45-degree view |
| Esc or the pad’s Back button | Return to the same song and difficulty |

| Dancer above arrows (default) | Side by side |
| --- | --- |
| ![Springtime paused with the dancer centered above the four receptors](Docs/media/footnotes-dancer-stacked.png) | ![The same step paused with the note field on the left and the dancer on the right](Docs/media/footnotes-dancer.png) |

<a id="convert-a-keyboard-chart-for-a-pad"></a>

## Convert a chart for pad play

On the song wheel, highlight a four-arrow **Dance Single** chart and press **P** to make a **Pad version**. The source can be a keyboard or pad chart. On a pad, hold **Select** and press **Up**. If P is already mapped to a game control, the keyboard shortcut is **Ctrl+Shift+P**. The wheel shows an estimated completion percentage as StepMania checks the source chart, tries repairs, and verifies the result. You can keep browsing during conversion. Press the shortcut again to cancel, or browse to another chart.

Once the pad version is selected, press **Enter** to play or **D** to watch the dancer. Press **P** again to return to the source chart. The wheel shows the verified music rate, the peak press counts over one and four seconds, and how many rhythmic rows survived or changed. A two-panel jump counts as one row and two presses. The generated edit has its own scores and replays.

The converter keeps the song and beat timings, tries alternative panels, simplifies chords, and thins dense passages when needed. It can turn a lift into a tap or a roll into a hold of the same duration. Before offering a version, StepMania checks that its **Minimal effort** dancer can hit every remaining note, sustain every hold, avoid mines and finish with **zero fast beats** at the selected music rate. If the search cannot meet those conditions, the wheel reports that outcome.

### Adjust density and music rate

Under **Options → Advanced Options**, **Pad sustained presses/sec** defaults to **4** and **Pad burst presses/sec** defaults to **6**. With these settings, every rolling four-second interval contains at most 16 panel presses, and every one-second interval contains at most 6. Consecutive step rows are at least 167 ms apart (rounded), and the same foot or panel gets at least 250 ms before its next strike. A hold counts once when it starts. Both settings accept whole numbers from 1 to 10. Lower either setting for a gentler chart.

**Song Modifiers → Rate** sets the playback speed before a song. If this screen is hidden, set **Options → Display Options → UI Options → Show Song Options** to **Show** from the title menu. After selecting your chart, press **Start** (**Enter** on the keyboard) again at the options prompt, then finish **Select Modifiers** to reach **Song Modifiers**.

At **1.25×**, two steps that are 250 ms apart at normal speed (**1.00×**) arrive 200 ms apart. The converter may keep fewer steps at the faster rate to meet the same limits.

### Read a converted chart name

The tag starts with the source difficulty or Edit description. On the “God Knows...” wheel, `KB Edit - S4 B6` is the keyboard conversion at normal speed. `S4` allows up to four panel presses per second averaged over four seconds. `B6` allows up to six in any one second. The **6** in the box to the right is the converted chart’s meter.

![God Knows song wheel showing the converted Hard chart at meter 5 and KB Edit at meter 6, alongside their source charts at meters 9 and 13.](Docs/media/converted-chart-names.png)

The pad conversion reads `Hard - S3 B5 1.25x`. Rates above or below normal always appear. To show `1.00x` at normal speed too, turn on **Options → Advanced Options → Show 1.00x on converted charts**. The setting also applies to previously saved versions.

### Keep or delete a version

StepMania saves each version in `Save/PadCharts/`. With the matching source chart installed, your versions reappear as **Edit** charts on the song wheel after a restart.

To keep another version with different limits, change them in **Advanced Options** and press **P** on the source chart again. If you change **Rate** before playing a saved version, StepMania finds or creates a version for that rate using the chart’s saved limits. During gameplay, **Shift + arrow** plays the same chart at the new tempo.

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

The **life-history graph** appears at the bottom-left during single-player gameplay and on the results screen. It updates as life changes and keeps the entire elapsed play in view, showing where life dropped or recovered. Its time axis follows elapsed play time even when you adjust speed.

![Evaluation screen with judgments, score, combo, and the completed life-history graph.](Docs/media/evaluation.png)

The graph supports P1-only and P2-only play. See the [life-history guide](Docs/LifeHistoryGraph.md) for layout settings and supported modes.

## Appearance and backgrounds

Songs use their own background images and videos. When no background artwork is available, a silent dancing-trio movie supplies the background; **Static Background** uses its still poster. Backgrounds play beneath the notes and gameplay information.

Use **Options → Theme Options → Fancy UI Background** to enable or disable title and menu motion. For artwork, colors, layout, and other appearance settings, see the [Chiikawa customization guide](Themes/chiikawa/README.md).

## Update a portable installation

Close the game and back up your installation. Extract the new package into a separate folder, then copy **`Program/`**, **`Scripts/`**, **`Themes/`**, and **`BackgroundEffects/`** into your existing game folder, replacing matching files. Copy **`Data/Defaults.ini`** for the default settings and **`Data/Footnotes/`** for the dancer and chart converter. Updating **`Docs/`** is optional.

Keep **`Save/`**, **`Songs/`**, **`Screenshots/`**, **`Logs/`**, and **`Portable.ini`**, along with any other personal content. `Save/` holds settings, profiles, play history, recordings, and your generated pad charts. Back up custom theme or script edits before replacing files. Archive any logs you want to retain, since normal startup rewrites the standard log files.

## Build from source

```sh
git clone --branch main https://github.com/chihduo/stepmania.git
cd stepmania
```

On Windows, install Visual Studio 2022 with C++ tools, CMake, Git, and PowerShell 7, then run:

```powershell
pwsh -File ci/Invoke-WindowsPortablePipeline.ps1
```

The pipeline builds an x64 Release executable, checks the portable layout and startup, and writes the ZIP and checksum to `out/`. See the [Windows build guide](Docs/WindowsPortablePipeline.md) for details. For Linux and macOS source builds, see the [CMake guide](Build/README.md) and [build/install notes](Build/INSTALL.md).

## Documentation and credits

- [Live playback controls](Docs/LiveGameplayRate.md)
- [Single-player recording and replay](Docs/SinglePlayerReplays.md)
- [Life-history graph](Docs/LifeHistoryGraph.md)
- [Appearance and customization](Themes/chiikawa/README.md)
- [Screenshots, videos, and capture details](Docs/media/README.md)
- [Development progress and verification](PROGRESS.md)

StepMania 6 builds on the work of the StepMania team, the sm-ssc contributors, and the theme and noteskin authors. Chiikawa illustrations and movies are AI-generated fan artwork. Theme development sources are maintained separately; see the [branch workflow](Docs/ChiikawaDevelopment.md).

See the [project license notices](Docs/Licenses.txt) and [third-party notices](Docs/license-ext). Included songs and libraries retain their respective licensing terms.
