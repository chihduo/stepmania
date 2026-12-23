// Command update is a standalone Windows GUI. Use system controls so the
// portable updater needs no installer, web view, or third-party runtime.
package main

import (
	"context"
	"errors"
	"os"
	"path/filepath"
	"runtime"
	"syscall"
	"unsafe"

	"github.com/chihduo/stepmania/Utils/Updater"
)

var (
	user                                     = syscall.NewLazyDLL("user32.dll")
	kernel                                   = syscall.NewLazyDLL("kernel32.dll")
	gdi                                      = syscall.NewLazyDLL("gdi32.dll")
	createWindow                             = user.NewProc("CreateWindowExW")
	dialog                                   = user.NewProc("MessageBoxW")
	window, check, restore, status, instance uintptr
	cancel                                   context.CancelFunc
	closing                                  bool
)

const (
	wmDone    = 0x8001
	checkID   = 101
	restoreID = 102
	closeID   = 103
	title     = "StepMania Update"
)

func wide(s string) *uint16 { p, _ := syscall.UTF16PtrFromString(s); return p }

type screen struct{}

func (screen) Status(text string) {
	user.NewProc("SetWindowTextW").Call(status, uintptr(unsafe.Pointer(wide(text))))
}
func (screen) Confirm(caption, text string) bool {
	// MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2
	answer, _, _ := dialog.Call(window, uintptr(unsafe.Pointer(wide(text))), uintptr(unsafe.Pointer(wide(caption))), 0x134)
	return answer == 6
}

func showError(err error) {
	dialog.Call(window, uintptr(unsafe.Pointer(wide(err.Error()))), uintptr(unsafe.Pointer(wide(title))), 0x10)
}

func enableButtons(enable uintptr) {
	for _, handle := range []uintptr{check, restore} {
		user.NewProc("EnableWindow").Call(handle, enable)
	}
}

func start(rollback bool) {
	if cancel != nil {
		return
	}
	enableButtons(0)
	ctx, stop := context.WithCancel(context.Background())
	cancel = stop
	go func() {
		defer user.NewProc("PostMessageW").Call(window, wmDone, 0, 0)
		ui := screen{}
		exe, err := os.Executable()
		if err == nil {
			err = updater.Run(ctx, filepath.Dir(exe), rollback, ui)
		}
		if err != nil && !errors.Is(err, context.Canceled) {
			ui.Status("Could not complete the operation. See the error message for details.")
			showError(err)
		}
	}()
}

func windowProc(hwnd, msg, w, l uintptr) uintptr {
	switch msg {
	case 0x111: // WM_COMMAND
		switch uint16(w) {
		case checkID:
			start(false)
		case restoreID:
			start(true)
		case closeID:
			user.NewProc("PostMessageW").Call(hwnd, 0x10, 0, 0)
		}
	case wmDone:
		if cancel == nil {
			return 0
		}
		cancel()
		cancel = nil
		if closing {
			user.NewProc("DestroyWindow").Call(hwnd)
		} else {
			enableButtons(1)
		}
	case 0x10: // WM_CLOSE
		if cancel != nil {
			closing = true
			cancel()
		} else {
			user.NewProc("DestroyWindow").Call(hwnd)
		}
	case 2: // WM_DESTROY
		user.NewProc("PostQuitMessage").Call(0)
	default:
		result, _, _ := user.NewProc("DefWindowProcW").Call(hwnd, msg, w, l)
		return result
	}
	return 0
}

func font(size, weight int) uintptr {
	handle, _, _ := gdi.NewProc("CreateFontW").Call(uintptr(-size), 0, 0, 0, uintptr(weight), 0, 0, 0, 1, 0, 0, 5, 0, uintptr(unsafe.Pointer(wide("Segoe UI"))))
	return handle
}

func child(kind, text string, x, y, width, height, id, face uintptr) uintptr {
	style := uintptr(0x50000080) // WS_CHILD | WS_VISIBLE | SS_NOPREFIX
	if id != 0 {
		style = 0x50010000
	} // WS_TABSTOP
	handle, _, _ := createWindow.Call(0, uintptr(unsafe.Pointer(wide(kind))), uintptr(unsafe.Pointer(wide(text))), style, x, y, width, height, window, id, instance, 0)
	user.NewProc("SendMessageW").Call(handle, 0x30, face, 1) // WM_SETFONT
	return handle
}

func main() {
	runtime.LockOSThread()
	instance, _, _ = kernel.NewProc("GetModuleHandleW").Call(0)
	cursor, _, _ := user.NewProc("LoadCursorW").Call(0, 32512)
	class := struct {
		size, style                        uint32
		proc                               uintptr
		classExtra, windowExtra            int32
		instance, icon, cursor, background uintptr
		menu, name                         *uint16
		smallIcon                          uintptr
	}{proc: syscall.NewCallback(windowProc), instance: instance, cursor: cursor, background: 16, name: wide("StepManiaPortableUpdater")}
	class.size = uint32(unsafe.Sizeof(class))
	atom, _, err := user.NewProc("RegisterClassExW").Call(uintptr(unsafe.Pointer(&class)))
	if atom == 0 {
		showError(err)
		return
	}
	width, _, _ := user.NewProc("GetSystemMetrics").Call(0)
	height, _, _ := user.NewProc("GetSystemMetrics").Call(1)
	window, _, err = createWindow.Call(0, atom, uintptr(unsafe.Pointer(wide(title))), 0xca0000, (width-504)/2, (height-238)/2, 504, 238, 0, 0, instance, 0)
	if window == 0 {
		showError(err)
		return
	}
	body, heading := font(16, 400), font(23, 600)
	child("STATIC", "StepMania 6.0  ·  Windows x64", 24, 17, 448, 34, 0, heading)
	status = child("STATIC", "Checking installation…", 25, 60, 445, 68, 0, body)
	check = child("BUTTON", "Check for updates", 24, 140, 152, 36, checkID, body)
	restore = child("BUTTON", "Restore previous build", 184, 140, 185, 36, restoreID, body)
	child("BUTTON", "Close", 377, 140, 88, 36, closeID, body)
	user.NewProc("ShowWindow").Call(window, 5)
	start(false)
	var msg [6]uintptr // MSG on Windows x64
	for {
		ok, _, _ := user.NewProc("GetMessageW").Call(uintptr(unsafe.Pointer(&msg)), 0, 0, 0)
		if int32(ok) <= 0 {
			return
		}
		handled, _, _ := user.NewProc("IsDialogMessageW").Call(window, uintptr(unsafe.Pointer(&msg)))
		if handled == 0 {
			user.NewProc("TranslateMessage").Call(uintptr(unsafe.Pointer(&msg)))
			user.NewProc("DispatchMessageW").Call(uintptr(unsafe.Pointer(&msg)))
		}
	}
}
