"""Render the no-marker menu with the existing Linux executable; never build.

Uses the earlier isolated dashboard fixture's resources and native input helper.
The preview-only overlay removes the old binary's prefix, matching the pending
one-line C++ change. Uploads are disabled. All output is under ignored out/.
"""
from pathlib import Path
import hashlib
import importlib.util
import json
import os
import re
import shutil
import subprocess
import time

ROOT = Path(__file__).resolve().parents[4]
MAIN = ROOT.parent / "stepmania"
OLD = ROOT / "out/dashboard-visual"
BASE = ROOT / "out/dashboard-menu-preview"
GAME = BASE / "game"
EXE = MAIN / "stepmania-debug"
DISPLAY = ":111"
LABELS = ["Upload / Retry", "Set GitHub Token", "Open Dashboard", "Open Build Log", "Back"]


def fingerprint(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def setup():
    GAME.mkdir(parents=True, exist_ok=True)
    for name in ("Announcers", "BGAnimations", "BackgroundEffects", "BackgroundTransitions",
                 "Characters", "Courses", "NoteSkins", "Portable.ini", "Scripts", "Songs"):
        target = GAME / name
        if not target.exists():
            target.symlink_to((OLD / "game" / name).resolve())
    shutil.copytree(OLD / "game/Data", GAME / "Data", dirs_exist_ok=True)
    (GAME / "Save").mkdir(exist_ok=True)
    for name in ("Preferences.ini", "ThemePrefs.ini", "Keymaps.ini"):
        shutil.copy2(OLD / "game/Save" / name, GAME / "Save" / name)
    shutil.copytree(OLD / "game/Save/UserPrefs", GAME / "Save/UserPrefs", dirs_exist_ok=True)
    themes = GAME / "Themes"
    themes.mkdir(exist_ok=True)
    for theme in (ROOT / "Themes").iterdir():
        target = themes / theme.name
        if theme.is_dir() and not target.exists():
            target.symlink_to(theme)
    preview = themes / "dashboardpreview"
    (preview / "BGAnimations").mkdir(parents=True, exist_ok=True)
    (preview / "Graphics").mkdir(exist_ok=True)
    (preview / "ThemeInfo.ini").write_text("[ThemeInfo]\nDisplayName=Menu preview\nAuthor=Local fixture\n")
    (preview / "metrics.ini").write_text("[Global]\nFallbackTheme=chiikawa\n")
    shutil.copy2(Path(__file__).with_name("overlay.lua"), preview / "BGAnimations/ScreenDashboardUpload overlay.lua")
    shutil.copy2(OLD / "game/Themes/dashboardtest/Graphics/ScreenTitleMenu scroll.lua",
                 preview / "Graphics/ScreenTitleMenu scroll.lua")
    if not (GAME / "stepmania-debug").exists():
        os.link(EXE, GAME / "stepmania-debug")


def static(screen, width):
    values = dict(Windowed=1, SoundDrivers="Null", VideoRenderers="opengl", ShowLoadingWindow=0,
                  UpdateCheckEnable=0, LogToDisk=1, ForceLogFlush=1, ShowStats=0,
                  Theme="dashboardpreview", DefaultTheme="chiikawa", DisplayWidth=width,
                  DisplayHeight=720, DisplayAspectRatio=width / 720, TestInitialScreen=screen,
                  DashboardEnabled=0, DashboardRepository="", DashboardProfile="machine")
    (GAME / "Data/Static.ini").write_text("[Options]\n" + "".join(f"{k}={v}\n" for k, v in values.items()))


def main():
    before = fingerprint(EXE)
    setup()
    spec = importlib.util.spec_from_file_location("native", OLD / "native.py")
    n = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(n)
    n.BASE, n.GAME, n.DISPLAY = BASE, GAME, DISPLAY
    assert not Path("/tmp/.X111-lock").exists(), "Preview display is already in use"
    server = subprocess.Popen([str(MAIN / "out/readme-demo/xserver/usr/bin/Xvfb"), DISPLAY,
                               "-screen", "0", "1280x768x24", "-nolisten", "tcp", "-noreset"],
                              stdout=(BASE / "xvfb.log").open("w"), stderr=subprocess.STDOUT)
    process = None
    cases = []
    try:
        time.sleep(.7)
        for width, screen in ((1280, "ScreenTitleMenu"), (1280, "ScreenDashboardUpload"),
                              (960, "ScreenDashboardUpload")):
            static(screen, width)
            process = subprocess.Popen([str(GAME / "stepmania-debug")], cwd=GAME,
                                       env=dict(os.environ, DISPLAY=DISPLAY, LIBGL_ALWAYS_SOFTWARE="1"),
                                       stdout=(BASE / "game-output.log").open("w"), stderr=subprocess.STDOUT)
            time.sleep(5)
            assert process.poll() is None, "Preview game exited"
            n.connect()
            tree = subprocess.check_output(["xwininfo", "-display", DISPLAY, "-root", "-tree"], text=True)
            window = re.search(r'(0x[0-9a-f]+) "StepMania', tree)
            assert window
            n.X.XSetInputFocus(n.d, int(window.group(1), 16), 1, 0)
            n.X.XFlush(n.d)
            if screen == "ScreenTitleMenu":
                path = GAME / "Save/title-font-Upload_Statistics.json"
                normal = json.loads(path.read_text())
                n.tap("Down")
                time.sleep(.6)
                selected = json.loads(path.read_text())
                assert normal["zoom"] == .75 and selected["zoom"] == 1
                n.shot("title-menu-reference")
            else:
                for selected_index in range(5):
                    time.sleep(.4)
                    rows = json.loads((GAME / "Save/menu-preview.json").read_text())
                    assert [r["text"] for r in rows] == LABELS
                    for i, row in enumerate(rows):
                        reference = selected if i == selected_index else normal
                        assert row["zoom"] == reference["zoom"]
                        assert row["unzoomed_height"] == reference["unzoomed_height"]
                        color = [163/255, 55/255, 92/255] if i == selected_index else [81/255, 34/255, 50/255]
                        assert all(abs(a-b) < .002 for a, b in zip(row["color"], color))
                        assert row["x"] - row["width"]/2 >= 0
                    assert all(a["y"]+a["height"]/2 < b["y"]-b["height"]/2 for a,b in zip(rows,rows[1:]))
                    cases.append(dict(width=width, selected=LABELS[selected_index], rows=rows))
                    if selected_index == 0:
                        n.shot(f"upload-menu-{width}")
                    if width == 1280 and selected_index == 1:
                        n.shot("upload-menu-token-selected")
                    n.tap("Down")
                n.tap("Escape")
                time.sleep(1)
                assert 'PushScreen: "ScreenTitleMenu"' in (GAME / "Logs/log.txt").read_text(errors="replace")
            log = (GAME / "Logs/log.txt").read_text(errors="replace")
            assert not re.search(r"Lua (?:runtime )?error|Script error|Error playing command|Unknown screen class", log, re.I)
            shutil.copy2(GAME / "Logs/log.txt", BASE / f"{screen}-{width}.log")
            process.terminate()
            process.wait(timeout=10)
            process = None
        assert fingerprint(EXE) == before
        (BASE / "verification.json").write_text(json.dumps(dict(
            executable_sha256=before, no_build=True, preview_override="Remove old binary's > prefix only",
            title=dict(normal=normal, selected=selected), cases=cases), indent=2) + "\n")
        print("PASS: all five selections at 16:9 and 4:3, title font/scale/color parity, clean logs, unchanged executable")
    finally:
        if process and process.poll() is None:
            process.terminate()
            process.wait(timeout=10)
        server.terminate()
        server.wait(timeout=10)


if __name__ == "__main__":
    main()
