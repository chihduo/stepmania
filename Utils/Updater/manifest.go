// Package updater implements the Windows portable release format and installer.
// The packager and the client deliberately share the same path and hash checks.
package updater

import (
	"crypto/sha256"
	"encoding/json"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path"
	"regexp"
	"strconv"
	"strings"
)

const (
	ManifestName = "StepMania-build.json"
	FullName     = "StepMania-6.0-windows-x64-portable.zip"
	executable   = "Program/StepMania.exe"
	maxManifest  = 4 << 20
	maxArchive   = 1 << 30
)

type Manifest struct {
	Format int               `json:"format"`
	Build  string            `json:"build"`
	Commit string            `json:"commit"`
	Files  map[string]string `json:"files"`
	// Only differences from the preceding release. Empty means newly added.
	From   string            `json:"from,omitempty"`
	Before map[string]string `json:"before,omitempty"`
}

func (m *Manifest) PatchName() string { return "StepMania-from-" + m.From + ".zip" }

var (
	versionPattern = regexp.MustCompile(`^(0|[1-9][0-9]{0,8})\.(0|[1-9][0-9]{0,8})$`)
	shaPattern     = regexp.MustCompile(`^[0-9a-f]{64}$`)
	commitPattern  = regexp.MustCompile(`^[0-9a-f]{40}$`)
	devicePattern  = regexp.MustCompile(`(?i)^(CON|PRN|AUX|NUL|COM[0-9¹²³]|LPT[0-9¹²³]|CONIN\$|CONOUT\$) *(?:\.|$)`)
)

func version(v string) int64 {
	if !versionPattern.MatchString(v) {
		return -1
	}
	n, r, _ := strings.Cut(v, ".")
	a, _ := strconv.ParseInt(n, 10, 64)
	b, _ := strconv.ParseInt(r, 10, 64)
	return a*1_000_000_000 + b
}

func safeName(s string) bool {
	if !fs.ValidPath(s) || s == "." || strings.ContainsAny(s, `\:*?"<>|`) {
		return false
	}
	for _, c := range s {
		if c < 32 {
			return false
		}
	}
	for _, p := range strings.Split(s, "/") {
		if strings.HasSuffix(p, ".") || strings.HasSuffix(p, " ") || devicePattern.MatchString(p) {
			return false
		}
	}
	return true
}

// Never infer ownership from what's on the player's disk.
func managed(name string) bool {
	return strings.HasPrefix(name, "Program/") || strings.HasPrefix(name, "Scripts/") ||
		strings.HasPrefix(name, "Themes/") || strings.HasPrefix(name, "BackgroundEffects/") ||
		strings.HasPrefix(name, "Data/Footnotes/") || name == "Data/Defaults.ini"
}

func parseManifest(b []byte) (*Manifest, error) {
	var m Manifest
	if len(b) > maxManifest || json.Unmarshal(b, &m) != nil || m.Format != 1 ||
		version(m.Build) < 0 || !commitPattern.MatchString(m.Commit) {
		return nil, fmt.Errorf("invalid or unsupported %s", ManifestName)
	}
	if m.From != "" && (version(m.From) < 0 || version(m.From) >= version(m.Build)) {
		return nil, fmt.Errorf("invalid patch version")
	}
	seen := make(map[string]string)
	for _, files := range []map[string]string{m.Files, m.Before} {
		for name := range files {
			k := strings.ToUpper(name)
			if !managed(name) || !safeName(name) || (seen[k] != "" && seen[k] != name) {
				return nil, fmt.Errorf("unsafe or duplicate update path %q", name)
			}
			seen[k] = name
		}
	}
	for name, h := range m.Files {
		if !shaPattern.MatchString(h) {
			return nil, fmt.Errorf("invalid hash for %s", name)
		}
	}
	for name, h := range m.Before {
		if m.From == "" || h == m.Files[name] || (h != "" && !shaPattern.MatchString(h)) {
			return nil, fmt.Errorf("invalid patch entry %s", name)
		}
	}
	for _, name := range []string{executable, "Program/StepMania.vdi", "Data/Defaults.ini", "Data/Footnotes/dancer.js", "Themes/chiikawa/metrics.ini"} {
		if m.Files[name] == "" {
			return nil, fmt.Errorf("missing required file %s", name)
		}
	}
	return &m, nil
}

func digest(r io.Reader) (string, error) {
	sum := sha256.New()
	if _, err := io.Copy(sum, r); err != nil {
		return "", err
	}
	return fmt.Sprintf("%x", sum.Sum(nil)), nil
}

func fileHash(root *os.Root, name string) (string, error) {
	f, err := root.Open(name)
	if os.IsNotExist(err) {
		return "", nil
	}
	if err != nil {
		return "", err
	}
	defer f.Close()
	return digest(f)
}

// Check each component too: even a link into this installation (e.g. Themes
// pointing at Save) must never redirect a write. os.Root also confines opens.
func checkPath(root *os.Root, name string) error {
	for part := name; part != "."; part = path.Dir(part) {
		info, err := root.Lstat(part)
		if os.IsNotExist(err) {
			continue
		}
		if err != nil {
			return err
		}
		if !info.Mode().IsRegular() && !info.IsDir() || (part != name && !info.IsDir()) {
			return fmt.Errorf("unexpected link or special file at %s", part)
		}
	}
	return nil
}

func readSmall(root *os.Root, name string) ([]byte, error) {
	if err := checkPath(root, name); err != nil {
		return nil, err
	}
	f, err := root.Open(name)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	b, err := io.ReadAll(io.LimitReader(f, maxManifest+1))
	if err == nil && len(b) > maxManifest {
		err = fmt.Errorf("%s exceeds the metadata size limit", name)
	}
	return b, err
}
