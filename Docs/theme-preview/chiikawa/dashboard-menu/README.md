# Upload menu without a selection marker

The upload actions use the title menu's Roboto Condensed Bold 48px font, 1.0 selected / 0.75 unselected zoom, pink selected text, brown unselected text and one-pixel default shadow. Selection has no `>` prefix.

![Upload menu at 1280 by 720](upload-menu-1280.png)

[4:3 preview](upload-menu-960.png)

These Linux captures use software OpenGL and Null audio. The runtime theme sets the focus color and clears the prefix supplied by Windows build 23.1. Current engine sources pass each action's plain label directly. The test overlay reads the displayed labels and focus styles. [Observer](overlay.lua)

The setup warning is real for this isolated fixture: uploads are disabled, and no user profile or credentials are used. It does not describe the player's Windows configuration.

All five selections at 16:9 and 4:3 match the title-menu font heights, zoom and colors, with non-overlapping rows and clean Lua logs. Returning to the title works. The executable SHA-256 is unchanged. Detailed geometry and logs are under ignored `out/dashboard-menu-preview/`.

Run `python3 Docs/theme-preview/chiikawa/dashboard-menu/preview.py` in the feature worktree to reproduce using the existing `out/dashboard-visual/` fixture, sibling checkout's Linux binary and Xvfb. A separate Wine check reproduced the prefix in stock Windows build 23.1 and verified all five focus positions, wrapping and Back after updating `Themes/chiikawa/metrics.ini`.
