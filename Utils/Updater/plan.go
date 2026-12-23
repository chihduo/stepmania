package updater

import (
	"crypto/sha256"
	"errors"
	"fmt"
	"maps"
	"os"
	"slices"
	"strings"
)

type change struct {
	Name   string
	Before string
	After  string
}

type transaction struct {
	Source  string
	Target  string
	Changes []change
}

type plan struct {
	transaction
	conflicts []string
	asset     string
	bytes     int64
}

func (p *plan) preview() string {
	var action string
	switch p.asset {
	case "":
		action = "No game download needed"
	case FullName:
		action = "Full download"
	default:
		action = "Incremental download"
	}
	if p.bytes > 0 {
		action += fmt.Sprintf(" (%.1f MiB)", float64(p.bytes)/(1<<20))
	}
	return fmt.Sprintf("%s  →  %s\n%d game files to change. %s.", p.Source, p.Target, len(p.Changes), action)
}

func (p *plan) warning() string {
	if len(p.conflicts) == 0 {
		return ""
	}
	names := p.conflicts[:min(12, len(p.conflicts))]
	s := fmt.Sprintf("%d files may contain local edits:\n\n%s", len(p.conflicts), strings.Join(names, "\n"))
	if more := len(p.conflicts) - len(names); more > 0 {
		s += fmt.Sprintf("\n…and %d more.", more)
	}
	return s + "\n\nOlder installations may have no recorded hashes. Back up and replace these files? Choose No to leave everything unchanged."
}

func (i *installation) plan(r *release) (*plan, error) {
	m := r.manifest
	p := &plan{transaction: transaction{Source: i.label, Target: m.Build}}
	if version(m.Build) <= version(i.label) {
		return nil, nil
	}
	existing := make(map[string]string)
	if i.installed != nil {
		existing = i.installed.Files
	} else if m.From != "" {
		// A pre-updater installation can still match the previous executable.
		// Reconstruct its baseline from the patch instead of trusting all
		// local files. Every changed file is checked separately below.
		prior := maps.Clone(m.Files)
		for name, hash := range m.Before {
			if hash == "" {
				delete(prior, name)
			} else {
				prior[name] = hash
			}
		}
		if prior[executable] == i.exeHash {
			existing = prior
			p.Source = m.From
		}
	}
	canPatch := m.From != "" && r.available(m.PatchName())
	names := maps.Clone(m.Files)
	maps.Copy(names, existing)
	for _, name := range slices.Sorted(maps.Keys(names)) {
		if err := checkPath(i.root, name); err != nil {
			return nil, err
		}
		current, err := fileHash(i.root, name)
		if err != nil {
			return nil, err
		}
		before, after := existing[name], m.Files[name]
		if current == after {
			continue
		}
		// Preserve customizations when upstream didn't change the file.
		// Retire only exact unmodified files owned by the previous build.
		if current != "" && (before == after || after == "" && current != before) {
			continue
		}
		if current != "" && current != before {
			p.conflicts = append(p.conflicts, name)
		}
		p.Changes = append(p.Changes, change{name, current, after})
		if after != "" {
			if _, inPatch := m.Before[name]; !inPatch {
				canPatch = false
			}
			p.asset = FullName
		}
	}
	if p.asset != "" && canPatch && r.assets[m.PatchName()].Size < r.assets[FullName].Size {
		p.asset = m.PatchName()
	}
	p.bytes = r.assets[p.asset].Size
	return p, nil
}

type installation struct {
	root         *os.Root
	lock         *os.File
	installed    *Manifest
	exeHash      string
	label        string
	metadataHash string
}

func (i *installation) close() {
	if i.lock != nil {
		i.lock.Close()
	}
	i.root.Close()
}

func (i *installation) load() error {
	for _, name := range []string{"Portable.ini", executable, "Data/Defaults.ini"} {
		if err := checkPath(i.root, name); err != nil {
			return err
		}
		if st, err := i.root.Lstat(name); err != nil || !st.Mode().IsRegular() {
			return errors.New("Place Update StepMania.exe next to Portable.ini in the extracted StepMania folder.")
		}
	}
	var err error
	i.exeHash, err = fileHash(i.root, executable)
	if err != nil {
		return err
	}
	b, err := readSmall(i.root, ManifestName)
	if os.IsNotExist(err) {
		// Identify the last pre-updater portable build and the older dancer
		// build by their official executable hashes. This is display/version
		// information only. It never establishes ownership of other files.
		switch i.exeHash {
		case "5d3b30a368fb83006892d4ebe421424f705c24c585a96a72e97d90e6abab284c":
			i.label = "34.1"
		case "49f98acbf21ff352e64d7d96f8ca9724e17a5709383b9bb2faf63b437da45068":
			i.label = "40.1"
		default:
			i.label = "Earlier portable build"
		}
		return nil
	}
	if err != nil {
		return err
	}
	i.installed, err = parseManifest(b)
	if err != nil {
		return err
	}
	i.label = i.installed.Build
	i.metadataHash = fmt.Sprintf("%x", sha256.Sum256(b))
	return nil
}
