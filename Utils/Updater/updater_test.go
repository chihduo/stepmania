package updater

import (
	"archive/zip"
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/json"
	"fmt"
	"io"
	"maps"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

const (
	metrics   = "Themes/chiikawa/metrics.ini"
	dancer    = "Data/Footnotes/dancer.js"
	patchName = "StepMania-from-34.1.zip"
)

func must(t *testing.T, err error) {
	t.Helper()
	if err != nil {
		t.Fatal(err)
	}
}
func put(t *testing.T, dir, name, body string) {
	t.Helper()
	dest := filepath.Join(dir, name)
	must(t, os.MkdirAll(filepath.Dir(dest), 0755))
	must(t, os.WriteFile(dest, []byte(body), 0644))
}
func getFile(t *testing.T, dir, name string) []byte {
	t.Helper()
	b, err := os.ReadFile(filepath.Join(dir, name))
	must(t, err)
	return b
}
func check(t *testing.T, dir, name, body string) {
	t.Helper()
	if body == "" {
		if _, err := os.Stat(filepath.Join(dir, name)); !os.IsNotExist(err) {
			t.Fatalf("expected %s absent, got %v", name, err)
		}
	} else if string(getFile(t, dir, name)) != body {
		t.Fatalf("unexpected content at %s", name)
	}
}

// Intercept only the transport. Exercise the release API, asset hashes,
// archive validation, preview, commit and rollback through the real client.
type server struct {
	files     map[string][]byte
	corrupt   string
	downloads []string
}

func (s *server) RoundTrip(req *http.Request) (*http.Response, error) {
	var data []byte
	if req.URL.String() == "https://api.github.com/repos/"+repo+"/releases/latest" {
		var assets []asset
		for name, b := range s.files {
			assets = append(assets, asset{name, int64(len(b)), fmt.Sprintf("sha256:%x", sha256.Sum256(b))})
		}
		data, _ = json.Marshal(map[string]any{"tag_name": "windows-40.1", "assets": assets})
	} else {
		name, ok := strings.CutPrefix(req.URL.String(), "https://github.com/"+repo+"/releases/download/windows-40.1/")
		if !ok || s.files[name] == nil {
			return nil, fmt.Errorf("unexpected request %s", req.URL)
		}
		s.downloads = append(s.downloads, name)
		data = s.files[name]
		if name == s.corrupt {
			data = data[:len(data)-1]
		}
	}
	return &http.Response{StatusCode: 200, Body: io.NopCloser(bytes.NewReader(data))}, nil
}
func (s *server) client() *http.Client { return &http.Client{Transport: s} }
func releaseFiles(t *testing.T, dir string) *server {
	s := &server{files: map[string][]byte{}}
	for _, name := range []string{ManifestName, FullName, patchName} {
		s.files[name] = getFile(t, dir, name)
	}
	return s
}

type dialog struct {
	prompts []string
	last    string
	decline int
}

func (d *dialog) Status(text string) { d.last = text }
func (d *dialog) Confirm(title, text string) bool {
	d.prompts = append(d.prompts, title+"\n"+text)
	return d.decline != len(d.prompts)
}

func fixture(t *testing.T) (string, *server) {
	t.Helper()
	old, next, out := t.TempDir(), t.TempDir(), t.TempDir()
	for _, dir := range []string{old, next} {
		for name, data := range map[string]string{
			"Portable.ini": "portable", executable: "old exe", "Program/StepMania.vdi": "symbols",
			"Data/Defaults.ini": "defaults", dancer: "old bot", metrics: "old theme",
			"Songs/Example/chart.sm": "bundled chart", "Scripts/unchanged.lua": "script",
		} {
			put(t, dir, name, data)
		}
	}
	put(t, old, "Scripts/removed.lua", "old")
	put(t, old, "Themes/removed.lua", "old")
	put(t, next, executable, "new exe")
	put(t, next, metrics, "new theme")
	put(t, next, dancer, "new bot")
	put(t, next, "Themes/new/file.lua", "new")
	must(t, Package(old, out, "34.1", strings.Repeat("a", 40), ""))
	must(t, Package(next, out, "40.1", strings.Repeat("b", 40), filepath.Join(old, ManifestName)))
	return old, releaseFiles(t, out)
}

var personal = []string{
	"Save/LocalProfiles/00000000/Stats.xml", "Save/Replays/recording", "Save/Edits/converted.edit",
	"Portable.ini", "Songs/Example/chart.sm", "Songs 2/pack/song/video.mp4", "VideoManager/project",
	"StepMania-Video-Backups/old.mp4", "Screenshots/image", "Logs/log.txt",
	"Themes/MyTheme/metrics.ini", "Scripts/unchanged.lua", "Themes/removed.lua",
}

func TestUpdateAndRestore(t *testing.T) {
	for _, usePatch := range []bool{true, false} {
		dir, s := fixture(t)
		if !usePatch {
			delete(s.files, patchName)
		}
		for _, name := range personal {
			put(t, dir, name, "mine")
		}
		put(t, dir, metrics, "edited theme")
		old := getFile(t, dir, ManifestName)
		ui := &dialog{decline: 2}
		must(t, run(t.Context(), dir, false, ui, s.client()))
		if len(ui.prompts) != 2 || !strings.Contains(ui.prompts[1], metrics) || len(s.downloads) != 1 {
			t.Fatal("missing pre-download conflict warning", ui, s.downloads)
		}
		check(t, dir, executable, "old exe")
		check(t, dir, metrics, "edited theme")
		ui = &dialog{}
		must(t, run(t.Context(), dir, false, ui, s.client()))
		if (s.downloads[2] == patchName) != usePatch {
			t.Fatal(s.downloads)
		}
		check(t, dir, executable, "new exe")
		check(t, dir, metrics, "new theme")
		check(t, dir, "Scripts/removed.lua", "")
		check(t, dir, "Themes/new/file.lua", "new")
		for _, name := range personal {
			check(t, dir, name, "mine")
		}
		must(t, run(t.Context(), dir, false, ui, s.client()))
		if len(ui.prompts) != 2 || len(s.downloads) != 4 {
			t.Fatal("repeat update", ui, s.downloads)
		}
		put(t, dir, dancer, "a later edit")
		if run(t.Context(), dir, true, ui, nil) == nil {
			t.Fatal("overwrote a new local edit during restore")
		}
		check(t, dir, dancer, "a later edit")
		put(t, dir, dancer, "new bot")
		must(t, run(t.Context(), dir, true, ui, nil))
		check(t, dir, executable, "old exe")
		check(t, dir, metrics, "edited theme")
		check(t, dir, "Scripts/removed.lua", "old")
		check(t, dir, "Themes/new/file.lua", "")
		check(t, dir, ManifestName, string(old))
		for _, name := range personal {
			check(t, dir, name, "mine")
		}
	}
}

func TestInterruptedAndFailedUpdate(t *testing.T) {
	for _, interrupted := range []bool{true, false} {
		dir, s := fixture(t)
		root, err := os.OpenRoot(dir)
		must(t, err)
		i := &installation{root: root}
		must(t, root.Mkdir(state, 0700))
		must(t, i.load())
		r, err := latest(t.Context(), s.client())
		must(t, err)
		p, err := i.plan(r)
		must(t, err)
		if interrupted {
			// Simulate process termination just after the first replacement.
			tr, err := i.stage(t.Context(), p, r, func(string) {})
			must(t, err)
			must(t, root.Rename(work, pending))
			c := tr.Changes[0]
			must(t, replace(root, c.Name, pending+"/new/"+c.Name, c.After))
			check(t, dir, dancer, "new bot")
			i.close()
			must(t, run(t.Context(), dir, false, &dialog{}, nil))
		} else {
			// Remove the second staged file to force an in-transaction error.
			err = i.install(t.Context(), p, r, func(status string) {
				if strings.HasPrefix(status, "Installing") {
					must(t, root.Remove(work+"/new/"+executable))
				}
			})
			if err == nil || !strings.Contains(err.Error(), "Previous files restored") {
				t.Fatalf("expected rollback: %v", err)
			}
			i.close()
		}
		check(t, dir, dancer, "old bot")
		check(t, dir, executable, "old exe")
		check(t, dir, pending, "")
	}
}

func TestConcurrentEdit(t *testing.T) {
	dir, s := fixture(t)
	root, err := os.OpenRoot(dir)
	must(t, err)
	defer root.Close()
	must(t, root.Mkdir(state, 0700))
	i := &installation{root: root}
	must(t, i.load())
	r, err := latest(t.Context(), s.client())
	must(t, err)
	p, err := i.plan(r)
	must(t, err)
	err = i.install(t.Context(), p, r, func(status string) {
		if strings.HasPrefix(status, "Installing") {
			put(t, dir, metrics, "concurrent edit")
		}
	})
	if err == nil {
		t.Fatal("overwrote a concurrent edit")
	}
	check(t, dir, dancer, "old bot")
	check(t, dir, executable, "old exe")
	check(t, dir, metrics, "concurrent edit")
	check(t, dir, pending, "")
}

func TestFirstRelease(t *testing.T) {
	dir, s := fixture(t)
	must(t, os.Remove(filepath.Join(dir, ManifestName)))
	m, err := parseManifest(s.files[ManifestName])
	must(t, err)
	m.Before = nil
	m.From = ""
	s.files[ManifestName], err = json.Marshal(m)
	must(t, err)
	delete(s.files, patchName)
	put(t, dir, metrics, "local theme")
	ui := &dialog{}
	must(t, run(t.Context(), dir, false, ui, s.client()))
	if len(ui.prompts) != 2 || !strings.Contains(ui.prompts[1], metrics) || s.downloads[1] != FullName {
		t.Fatal("missing legacy review", ui, s.downloads)
	}
	check(t, dir, "Scripts/removed.lua", "old") // no ownership record, so no deletion
	check(t, dir, metrics, "new theme")
	must(t, run(t.Context(), dir, true, ui, nil))
	check(t, dir, metrics, "local theme")
	check(t, dir, ManifestName, "")
}

func TestInvalidDownloads(t *testing.T) {
	for _, bad := range []string{ManifestName, patchName, "wrong file hash", "wrong version"} {
		dir, s := fixture(t)
		switch bad {
		case "wrong file hash", "wrong version":
			m, err := parseManifest(s.files[ManifestName])
			must(t, err)
			if bad == "wrong version" {
				m.Build = "41.1"
			} else {
				m.Files[metrics] = strings.Repeat("1", 64)
			}
			s.files[ManifestName], err = json.Marshal(m)
			must(t, err)
		default:
			s.corrupt = bad
		}
		if run(t.Context(), dir, false, &dialog{}, s.client()) == nil {
			t.Fatalf("accepted %s", bad)
		}
		check(t, dir, dancer, "old bot")
		check(t, dir, executable, "old exe")
		check(t, dir, pending, "")
	}
}

func TestPathGuards(t *testing.T) {
	_, s := fixture(t)
	m, err := parseManifest(s.files[ManifestName])
	must(t, err)
	for _, path := range []string{"Save/file", "Songs/song", "Portable.ini", "Program/../Save/profile", "Themes/NUL.dll",
		"Program/a:b", "Scripts/dir. /file", "Program/STEPmania.EXE", "Data/Footnotes/\\..\\bad"} {
		copy := *m
		copy.Files = maps.Clone(m.Files)
		copy.Files[path] = m.Files[metrics]
		data, _ := json.Marshal(copy)
		if _, err = parseManifest(data); err == nil {
			t.Fatalf("accepted path %q", path)
		}
	}
	for _, names := range [][]string{{"StepMania/../Save/Stats.xml"}, {"StepMania/Save/song"}, {"StepMania/" + metrics, "StepMania/" + strings.ToUpper(metrics)}} {
		var z zip.Reader
		for _, name := range names {
			z.File = append(z.File, &zip.File{FileHeader: zip.FileHeader{Name: name}})
		}
		if _, err = indexZip(&z, m, true); err == nil {
			t.Fatalf("accepted entries %v", names)
		}
	}
}

func TestDirectoryLink(t *testing.T) {
	dir, s := fixture(t)
	// Windows may require Developer Mode for creating a symlink.
	must(t, os.Rename(filepath.Join(dir, "Themes"), filepath.Join(dir, "Save")))
	if err := os.Symlink("Save", filepath.Join(dir, "Themes")); err != nil {
		t.Skipf("directory symlinks unavailable: %v", err)
	}
	// Wine 9 returns success for CreateSymbolicLink without creating a link.
	if _, err := os.Lstat(filepath.Join(dir, "Themes")); os.IsNotExist(err) {
		t.Skip("runtime did not create a directory symlink")
	} else {
		must(t, err)
	}
	if run(t.Context(), dir, false, &dialog{}, s.client()) == nil {
		t.Fatal("followed link")
	}
	check(t, dir, "Save/chiikawa/metrics.ini", "old theme")
}

func TestExclusiveLock(t *testing.T) {
	dir, _ := fixture(t)
	r, err := os.OpenRoot(dir)
	must(t, err)
	defer r.Close()
	must(t, r.Mkdir(state, 0700))
	f, err := lockFile(r)
	must(t, err)
	defer f.Close()
	if run(context.Background(), dir, true, &dialog{}, nil) == nil {
		t.Fatal("two concurrent updaters")
	}
}

// Optional end-to-end check on unpacked historical builds. Never modify the
// supplied game directory. Compare each installed file with the target hash.
func TestHistoricalBuild(t *testing.T) {
	sample := os.Getenv("STEPMANIA_TEST_BUILDS")
	if sample == "" {
		t.Skip("set STEPMANIA_TEST_BUILDS for the 34.1 to 40.1 integration test")
	}
	dir := t.TempDir()
	must(t, os.CopyFS(dir, os.DirFS(filepath.Join(sample, "34.1", "StepMania"))))
	must(t, os.Remove(filepath.Join(dir, ManifestName))) // original build predates updater
	put(t, dir, "Save/Edits/custom.edit", "player")
	put(t, dir, "Songs/Extra/Example/song.sm", "player")
	s := releaseFiles(t, filepath.Join(sample, "pack40"))
	ui := &dialog{}
	must(t, run(t.Context(), dir, false, ui, s.client()))
	t.Log(ui.prompts, s.downloads)
	if len(ui.prompts) != 1 || len(s.downloads) != 2 || s.downloads[1] != patchName || !strings.Contains(ui.prompts[0], "14 game files") {
		t.Fatal(ui, s.downloads)
	}
	root, err := os.OpenRoot(dir)
	must(t, err)
	defer root.Close()
	verify := func(data []byte) {
		m, err := parseManifest(data)
		must(t, err)
		for name, h := range m.Files {
			actual, err := fileHash(root, name)
			must(t, err)
			if actual != h {
				t.Fatal(name)
			}
		}
		t.Logf("Verified %s: %d files", m.Build, len(m.Files))
		check(t, dir, "Save/Edits/custom.edit", "player")
		check(t, dir, "Songs/Extra/Example/song.sm", "player")
	}
	verify(s.files[ManifestName])
	must(t, run(t.Context(), dir, true, ui, nil))
	verify(getFile(t, filepath.Join(sample, "pack34"), ManifestName))
	check(t, dir, ManifestName, "")
}
