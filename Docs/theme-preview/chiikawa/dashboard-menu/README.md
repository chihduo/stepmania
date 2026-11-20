# Upload menu without a selection marker

The upload actions use the title menu's Roboto Condensed Bold 48px font, 1.0 selected / 0.75 unselected zoom, pink selected text, brown unselected text and one-pixel default shadow. Selection has no `>` prefix.

![Upload menu at 1280 by 720](upload-menu-1280.png)

[4:3 preview](upload-menu-960.png)

These are unedited Linux engine captures with software OpenGL and Null audio. No executable was built. The existing binary still adds the old prefix, so the private [overlay](overlay.lua) removes only that text to preview the pending one-line `ScreenDashboardUpload.cpp` change. All fonts, positions, colors and focus animations come from the runtime theme. The overlay is a development fixture and must not be promoted into the runtime theme.

The setup warning is real for this isolated fixture: uploads are disabled, and no user profile or credentials are used. It does not describe the player's Windows configuration.

All five selections at 16:9 and 4:3 match the title-menu font heights, zoom and colors, with non-overlapping rows and clean Lua logs. Returning to the title works. The executable SHA-256 is unchanged. Detailed geometry and logs are under ignored `out/dashboard-menu-preview/`.

Run `python3 Docs/theme-preview/chiikawa/dashboard-menu/preview.py` in the feature worktree to reproduce using the existing `out/dashboard-visual/` fixture, sibling checkout's Linux binary and Xvfb. The script neither compiles nor uploads. Source promotion and Windows packaging remain deferred while this preview is reviewed.
