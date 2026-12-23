package updater

import (
	"context"
	"errors"
	"fmt"
	"net/http"
	"os"
)

type UI interface {
	Status(string)
	Confirm(title, message string) bool
}

// Run is also used for offline restore. Discovery and recovery never require
// an access token, a running game or a separately installed runtime.
func Run(ctx context.Context, dir string, restore bool, ui UI) error {
	return run(ctx, dir, restore, ui, client)
}

func run(ctx context.Context, dir string, restore bool, ui UI, c *http.Client) error {
	root, err := os.OpenRoot(dir)
	if err != nil {
		return err
	}
	i := &installation{root: root}
	defer i.close()
	if _, err = root.Lstat("Portable.ini"); err != nil {
		return errors.New("Put Update StepMania.exe in your extracted StepMania folder beside Portable.ini, then try again.")
	}
	if err = checkPath(root, state+"/lock"); err != nil {
		return err
	}
	if err = root.MkdirAll(state, 0700); err != nil {
		return err
	}
	if i.lock, err = lockFile(root); err != nil {
		return err
	}
	t, err := readTransaction(root, pending)
	if err != nil {
		return err
	}
	if t != nil {
		ui.Status("Recovering an interrupted update…")
		if err = i.restore(t, pending); err != nil {
			return err
		}
		ui.Status("Recovered " + t.Source + ". You can start StepMania again.")
		return nil
	}
	if restore {
		t, err = readTransaction(root, previous)
		if err != nil {
			return err
		}
		if t == nil {
			ui.Status("There is no previous build to restore.")
			return nil
		}
		if !ui.Confirm("Restore previous build", fmt.Sprintf("Return from %s to %s?\n\nOnly files changed by the last update will be restored. Your songs and Save folder will stay in place.", t.Target, t.Source)) {
			ui.Status("Restore cancelled. No files changed.")
			return nil
		}
		ui.Status("Restoring " + t.Source + "…")
		if err = i.restore(t, previous); err != nil {
			return err
		}
		ui.Status("Restored " + t.Source + ". You can start StepMania again.")
		return nil
	}
	if err = i.load(); err != nil {
		return err
	}
	ui.Status(fmt.Sprintf("Installed: %s\nChecking GitHub for updates…", i.label))
	r, err := latest(ctx, c)
	if err != nil {
		return err
	}
	if r == nil {
		ui.Status("Installed: " + i.label + "\nNo Windows release has been published yet.")
		return nil
	}
	ui.Status(fmt.Sprintf("Installed: %s     Available: %s\nComparing local files…", i.label, r.manifest.Build))
	p, err := i.plan(r)
	if err != nil {
		return err
	}
	if p == nil {
		ui.Status("Installed: " + i.label + "\nNo newer Windows release is available.")
		return nil
	}
	if err = ctx.Err(); err != nil {
		return err
	}
	ui.Status(p.preview())
	if !ui.Confirm("Update StepMania", p.preview()+"\n\nClose the game before continuing. A backup of this build will replace the last restore point.\n\nInstall now?") ||
		len(p.conflicts) > 0 && !ui.Confirm("Check local changes", p.warning()) {
		ui.Status("Update cancelled. No files changed.")
		return nil
	}
	if err = i.install(ctx, p, r, ui.Status); err != nil {
		return err
	}
	ui.Status("Installed " + p.Target + ". You can start StepMania again.")
	return nil
}
