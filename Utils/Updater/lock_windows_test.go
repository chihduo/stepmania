package updater

import (
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
)

// Hold a copy of this test process open under the game name. No game, renderer,
// profile, audio or user session is needed on the Windows runner.
func TestOpenGame(t *testing.T) {
	exe, err := os.Executable()
	must(t, err)
	if strings.EqualFold(filepath.Base(exe), "StepMania.exe") {
		_, _ = io.Copy(io.Discard, os.Stdin)
		return
	}
	stub := filepath.Join(t.TempDir(), "StepMania.exe")
	must(t, os.WriteFile(stub, getFile(t, filepath.Dir(exe), filepath.Base(exe)), 0700))
	cmd := exec.Command(stub, "-test.run=^TestOpenGame$")
	in, err := cmd.StdinPipe()
	must(t, err)
	must(t, cmd.Start())
	blocked := gameClosed()
	must(t, in.Close())
	must(t, cmd.Wait())
	if blocked == nil || !strings.Contains(blocked.Error(), "close StepMania") {
		t.Fatalf("open game not detected: %v", blocked)
	}
}
