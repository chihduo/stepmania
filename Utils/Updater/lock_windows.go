package updater

import (
	"fmt"
	"os"
	"strings"
	"syscall"
	"unsafe"
)

func lockFile(root *os.Root) (*os.File, error) {
	// Hold an exclusive byte-range lock until the handle closes. Windows
	// releases the lock if the process exits unexpectedly.
	f, err := root.OpenFile(state+"/lock", os.O_CREATE|os.O_RDWR, 0600)
	if err != nil {
		return nil, err
	}
	var ol syscall.Overlapped
	lock := syscall.NewLazyDLL("kernel32.dll").NewProc("LockFileEx")
	ok, _, e := lock.Call(f.Fd(), 3, 0, 1, 0, uintptr(unsafe.Pointer(&ol)))
	if ok == 0 {
		f.Close()
		return nil, fmt.Errorf("another updater may be running: %w", e)
	}
	return f, nil
}

func gameClosed() error {
	h, err := syscall.CreateToolhelp32Snapshot(syscall.TH32CS_SNAPPROCESS, 0)
	if err != nil {
		return err
	}
	defer syscall.CloseHandle(h)
	var entry syscall.ProcessEntry32
	entry.Size = uint32(unsafe.Sizeof(entry))
	for err = syscall.Process32First(h, &entry); err == nil; err = syscall.Process32Next(h, &entry) {
		if strings.EqualFold(syscall.UTF16ToString(entry.ExeFile[:]), "StepMania.exe") {
			return fmt.Errorf("close StepMania before updating or restoring")
		}
	}
	if err != syscall.ERROR_NO_MORE_FILES {
		return err
	}
	return nil
}
