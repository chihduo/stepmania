package updater

import (
	"archive/zip"
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"path"
	"strings"
)

const (
	state    = ".stepmania-updater"
	work     = state + "/work"
	pending  = state + "/pending"
	previous = state + "/previous"
	journal  = "/transaction.json"
)

func create(root *os.Root, name string, write func(*os.File) error) error {
	if err := root.MkdirAll(path.Dir(name), 0755); err != nil {
		return err
	}
	f, err := root.OpenFile(name, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0644)
	if err != nil {
		return err
	}
	if err = write(f); err == nil {
		err = f.Sync()
	}
	return errors.Join(err, f.Close())
}

func save(root *os.Root, name string, r io.Reader, want string) error {
	return create(root, name, func(f *os.File) error {
		h := sha256.New()
		if _, err := io.Copy(io.MultiWriter(f, h), r); err != nil {
			return err
		}
		if want != "" && fmt.Sprintf("%x", h.Sum(nil)) != want {
			return fmt.Errorf("SHA-256 mismatch for %s", name)
		}
		return nil
	})
}

func (i *installation) stageArchive(p *plan, r *release) error {
	f, err := i.root.Open(work + "/payload.zip")
	if err != nil {
		return err
	}
	defer f.Close()
	z, err := zip.NewReader(f, p.bytes)
	if err != nil {
		return err
	}
	files, err := indexZip(z, r.manifest, p.asset != FullName)
	if err != nil {
		return err
	}
	for _, c := range p.Changes {
		if c.After == "" {
			continue
		}
		entry := files[c.Name]
		if entry == nil {
			return fmt.Errorf("missing file %s", c.Name)
		}
		source, err := entry.Open()
		if err != nil {
			return err
		}
		err = save(i.root, work+"/new/"+c.Name, source, c.After)
		source.Close()
		if err != nil {
			return err
		}
	}
	return nil
}

func (i *installation) backup(c change) error {
	if c.Before == "" {
		return nil
	}
	f, err := i.root.Open(c.Name)
	if err != nil {
		return err
	}
	defer f.Close()
	return save(i.root, work+"/old/"+c.Name, f, c.Before)
}

// Assemble and verify the entire payload and backup before changing any live
// files. A directory rename publishes the journal as the recovery marker.
func (i *installation) stage(ctx context.Context, p *plan, r *release, status func(string)) (*transaction, error) {
	root := i.root
	if err := root.RemoveAll(work); err != nil {
		return nil, err
	}
	if err := root.Mkdir(work, 0700); err != nil {
		return nil, err
	}
	if p.asset != "" {
		err := create(root, work+"/payload.zip", func(f *os.File) error {
			return r.fetch(ctx, p.asset, f, func(n int) { status(fmt.Sprintf("Downloading %s  •  %d%%", p.Target, n)) })
		})
		if err != nil {
			return nil, err
		}
		status("Verifying game files…")
		if err = i.stageArchive(p, r); err != nil {
			return nil, err
		}
		if err = root.Remove(work + "/payload.zip"); err != nil {
			return nil, err
		}
	}
	hash := fmt.Sprintf("%x", sha256.Sum256(r.raw))
	if err := save(root, work+"/new/"+ManifestName, bytes.NewReader(r.raw), hash); err != nil {
		return nil, err
	}
	t := p.transaction
	t.Changes = append(t.Changes, change{ManifestName, i.metadataHash, hash})
	status("Backing up the current installation…")
	for _, c := range t.Changes {
		if err := checkPath(root, c.Name); err != nil {
			return nil, err
		}
		if err := i.backup(c); err != nil {
			return nil, err
		}
	}
	data, err := json.Marshal(t)
	if err != nil {
		return nil, err
	}
	if len(data) > maxManifest {
		return nil, errors.New("transaction too large")
	}
	if err = save(root, work+journal, bytes.NewReader(data), ""); err != nil {
		return nil, err
	}
	return &t, nil
}

func readTransaction(root *os.Root, dir string) (*transaction, error) {
	if _, err := root.Lstat(dir); os.IsNotExist(err) {
		return nil, nil
	} else if err != nil {
		return nil, err
	}
	b, err := readSmall(root, dir+journal)
	if err != nil {
		return nil, err
	}
	var t transaction
	if json.Unmarshal(b, &t) != nil || len(t.Changes) == 0 || version(t.Target) < 0 {
		return nil, errors.New("damaged update journal")
	}
	seen := map[string]bool{}
	for _, c := range t.Changes {
		k := strings.ToUpper(c.Name)
		if seen[k] || !safeName(c.Name) || (!managed(c.Name) && c.Name != ManifestName) ||
			c.Before == c.After || (c.Before != "" && !shaPattern.MatchString(c.Before)) ||
			(c.After != "" && !shaPattern.MatchString(c.After)) {
			return nil, fmt.Errorf("invalid recovery entry %q", c.Name)
		}
		seen[k] = true
	}
	if t.Changes[len(t.Changes)-1].Name != ManifestName {
		return nil, errors.New("incomplete update journal")
	}
	return &t, nil
}

func replace(root *os.Root, name, source, want string) error {
	if want == "" {
		return root.Remove(name)
	}
	if err := root.MkdirAll(path.Dir(name), 0755); err != nil {
		return err
	}
	return root.Rename(source, name)
}

func (i *installation) apply(t *transaction) error {
	for _, c := range t.Changes {
		if err := checkPath(i.root, c.Name); err != nil {
			return err
		}
		h, err := fileHash(i.root, c.Name)
		if err != nil {
			return err
		}
		if h != c.Before {
			return fmt.Errorf("%s changed during the update", c.Name)
		}
		if err = replace(i.root, c.Name, pending+"/new/"+c.Name, c.After); err != nil {
			return err
		}
	}
	// Commit point. A crash before this rename triggers recovery on next launch.
	if err := i.root.RemoveAll(previous); err != nil {
		return err
	}
	return i.root.Rename(pending, previous)
}

// Recovery is idempotent. Each atomic rename leaves either the old or the new
// file in place. Never overwrite edits made after an update.
func (i *installation) restore(t *transaction, dir string) error {
	if err := gameClosed(); err != nil {
		return err
	}
	var changes []change
	for _, c := range t.Changes {
		if err := checkPath(i.root, c.Name); err != nil {
			return err
		}
		h, err := fileHash(i.root, c.Name)
		if err != nil {
			return err
		}
		if h == c.Before {
			continue
		}
		if h != c.After {
			// During recovery a staged file still in new/ was never moved
			// into the game. Preserve a concurrent edit to that destination
			// while undoing earlier replacements. Deletes leave no staged file.
			if dir == pending {
				_, err := i.root.Lstat(pending + "/new/" + c.Name)
				if err == nil || c.After == "" && h != "" {
					continue
				}
			}
			return fmt.Errorf("%s was edited after the update. Move your edit aside and restore its installed contents first.", c.Name)
		}
		if c.Before != "" {
			name := dir + "/old/" + c.Name
			if err := checkPath(i.root, name); err != nil {
				return err
			}
			backup, err := fileHash(i.root, name)
			if err != nil {
				return err
			}
			if backup != c.Before {
				return fmt.Errorf("damaged backup of %s", c.Name)
			}
		}
		changes = append(changes, c)
	}
	if dir == previous {
		if err := i.root.Rename(previous, pending); err != nil {
			return err
		}
	}
	for _, c := range changes {
		if err := replace(i.root, c.Name, pending+"/old/"+c.Name, c.Before); err != nil {
			return err
		}
	}
	if err := i.root.RemoveAll(work); err != nil {
		return err
	}
	if err := i.root.Rename(pending, work); err != nil {
		return err
	}
	return i.root.RemoveAll(work)
}

func (i *installation) install(ctx context.Context, p *plan, r *release, status func(string)) error {
	if err := gameClosed(); err != nil {
		return err
	}
	defer i.root.RemoveAll(work)
	t, err := i.stage(ctx, p, r, status)
	if err != nil {
		return err
	}
	if err = ctx.Err(); err != nil {
		return err
	}
	if err = gameClosed(); err != nil {
		return err
	}
	status("Installing " + t.Target + "…")
	if err = i.root.Rename(work, pending); err != nil {
		return err
	}
	if err = i.apply(t); err != nil {
		status("Update failed. Restoring the previous files…")
		if rollback := i.restore(t, pending); rollback != nil {
			return fmt.Errorf("%v\nRecovery pending: %w. Close the game and run the updater again.", err, rollback)
		}
		return fmt.Errorf("Previous files restored. Update failed: %w", err)
	}
	return nil
}
