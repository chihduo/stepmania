//go:build unix

package updater

import (
	"os"
	"syscall"
)

// The packager and integration tests can run on a non-Windows build host.
func lockFile(root *os.Root) (*os.File, error) {
	f, err := root.OpenFile(state+"/lock", os.O_CREATE|os.O_RDWR, 0600)
	if err != nil {
		return nil, err
	}
	if err = syscall.Flock(int(f.Fd()), syscall.LOCK_EX|syscall.LOCK_NB); err != nil {
		f.Close()
		return nil, err
	}
	return f, nil
}

func gameClosed() error { return nil }
