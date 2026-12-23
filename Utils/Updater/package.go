package updater

import (
	"archive/zip"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"strings"
)

// Package reads only a clean staging directory. The full archive remains a
// standalone installation. A patch contains just the changed runtime files.
func Package(staging, out, build, commit, base string) error {
	root, err := os.OpenRoot(staging)
	if err != nil {
		return err
	}
	defer root.Close()
	m := Manifest{Format: 1, Build: build, Commit: commit, Files: make(map[string]string)}
	if err = fs.WalkDir(root.FS(), ".", func(name string, e fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		if name == "." {
			return nil
		}
		if !safeName(name) || !e.IsDir() && !e.Type().IsRegular() {
			return fmt.Errorf("unsafe staging path %s", name)
		}
		if name == state || name == "Save" || name == "Logs" || name == "Screenshots" || name == "Cache" {
			return fmt.Errorf("found local data in staging directory: %s", name)
		}
		if !e.IsDir() && managed(name) {
			m.Files[name], err = fileHash(root, name)
		}
		return err
	}); err != nil {
		return err
	}
	var prev *Manifest
	switch base {
	case "latest":
		r, err := latest(context.Background(), client)
		if err != nil {
			return err
		}
		if r != nil {
			prev = r.manifest
		}
	case "":
	default:
		b, err := os.ReadFile(base)
		if err != nil {
			return err
		}
		prev, err = parseManifest(b)
		if err != nil {
			return err
		}
	}
	if prev != nil {
		m.From = prev.Build
		m.Before = make(map[string]string)
		for name, h := range prev.Files {
			if m.Files[name] != h {
				m.Before[name] = h
			}
		}
		for name := range m.Files {
			if prev.Files[name] == "" {
				m.Before[name] = ""
			}
		}
	}
	data, err := json.MarshalIndent(&m, "", "  ")
	if err != nil {
		return err
	}
	if _, err = parseManifest(data); err != nil {
		return err
	}
	if err = root.WriteFile(ManifestName, data, 0644); err != nil {
		return err
	}
	if err = os.WriteFile(filepath.Join(out, ManifestName), data, 0644); err != nil {
		return err
	}
	if m.From != "" {
		if err = makeArchive(root, filepath.Join(out, m.PatchName()), &m, true); err != nil {
			return err
		}
	}
	return makeArchive(root, filepath.Join(out, FullName), &m, false)
}

func makeArchive(root *os.Root, dest string, m *Manifest, patch bool) error {
	f, err := os.Create(dest)
	if err != nil {
		return err
	}
	z := zip.NewWriter(f)
	err = fs.WalkDir(root.FS(), ".", func(name string, e fs.DirEntry, err error) error {
		if err != nil || name == "." {
			return err
		}
		if _, changed := m.Before[name]; patch && (!changed || e.IsDir()) {
			return nil
		}
		info, err := e.Info()
		if err != nil {
			return err
		}
		h, err := zip.FileInfoHeader(info)
		if err != nil {
			return err
		}
		h.Name = "StepMania/" + name
		if e.IsDir() {
			h.Name += "/"
		} else {
			h.Method = zip.Deflate
		}
		w, err := z.CreateHeader(h)
		if err != nil || e.IsDir() {
			return err
		}
		file, err := root.Open(name)
		if err != nil {
			return err
		}
		defer file.Close()
		_, err = io.Copy(w, file)
		return err
	})
	if err = errors.Join(err, z.Close(), f.Close()); err != nil {
		return err
	}
	// Validate the published bytes, including all managed paths, using the
	// same ZIP reader that runs on the player's machine.
	archive, err := zip.OpenReader(dest)
	if err != nil {
		return err
	}
	defer archive.Close()
	files, err := indexZip(&archive.Reader, m, patch)
	if err != nil {
		return err
	}
	for name, h := range m.Files {
		if _, ok := m.Before[name]; patch && !ok {
			continue
		}
		entry := files[name]
		if entry == nil {
			return fmt.Errorf("missing %s", name)
		}
		stream, err := entry.Open()
		if err != nil {
			return err
		}
		hash, err := digest(stream)
		stream.Close()
		if err != nil || hash != h {
			return fmt.Errorf("bad archive content for %s", name)
		}
	}
	fmt.Printf("%s (%d runtime files)\n", dest, len(files))
	return nil
}

// Only indexed files can be staged. A full ZIP also holds files for a fresh
// installation (songs, Portable.ini, etc.), which never reach the install plan.
func indexZip(z *zip.Reader, m *Manifest, patch bool) (map[string]*zip.File, error) {
	files := make(map[string]*zip.File)
	seen := make(map[string]bool)
	var total uint64
	for _, f := range z.File {
		name := strings.TrimSuffix(strings.ReplaceAll(f.Name, `\`, "/"), "/")
		key := strings.ToUpper(name)
		if !safeName(name) || seen[key] || (!f.Mode().IsRegular() && !f.Mode().IsDir()) {
			return nil, fmt.Errorf("unsafe or duplicate ZIP entry %q", f.Name)
		}
		seen[key] = true
		if f.Mode().IsDir() {
			continue
		}
		name, ok := strings.CutPrefix(name, "StepMania/")
		_, changed := m.Before[name]
		if !ok || patch && !changed {
			return nil, fmt.Errorf("unexpected ZIP entry %q", f.Name)
		}
		if m.Files[name] == "" {
			if patch || managed(name) {
				return nil, fmt.Errorf("unlisted file %q", name)
			}
			continue
		}
		if f.UncompressedSize64 > maxArchive-total {
			return nil, errors.New("oversized runtime archive")
		}
		total += f.UncompressedSize64
		files[name] = f
	}
	return files, nil
}
