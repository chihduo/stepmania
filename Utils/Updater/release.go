package updater

import (
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"strings"
	"time"
)

const repo = "chihduo/stepmania"
const TagPrefix = "windows-"

type asset struct {
	Name   string `json:"name"`
	Size   int64  `json:"size"`
	Digest string `json:"digest"`
}

type release struct {
	manifest *Manifest
	raw      []byte
	assets   map[string]asset
	url      string
	client   *http.Client
}

var client = &http.Client{
	Timeout: 15 * time.Minute,
	CheckRedirect: func(req *http.Request, via []*http.Request) error {
		if req.URL.Scheme != "https" || len(via) > 6 {
			return errors.New("unsafe download redirect")
		}
		return nil
	},
}

func get(ctx context.Context, c *http.Client, url string) (*http.Response, error) {
	req, err := http.NewRequestWithContext(ctx, http.MethodGet, url, nil)
	if err != nil {
		return nil, err
	}
	req.Header.Set("User-Agent", "StepMania-Portable-Updater/1")
	resp, err := c.Do(req)
	if err != nil {
		return nil, err
	}
	if resp.StatusCode != http.StatusOK {
		resp.Body.Close()
		if resp.StatusCode == http.StatusNotFound {
			return nil, fmt.Errorf("GitHub: %w", errMissing)
		}
		return nil, fmt.Errorf("GitHub returned %s. Check your connection or try later.", resp.Status)
	}
	return resp, nil
}

var errMissing = errors.New("release or asset unavailable")

// Only trust the configured public repository. Construct versioned URLs
// ourselves and verify the digests provided by the GitHub Releases API.
func latest(ctx context.Context, c *http.Client) (*release, error) {
	ctx, cancel := context.WithTimeout(ctx, 30*time.Second)
	defer cancel()
	res, err := get(ctx, c, "https://api.github.com/repos/"+repo+"/releases/latest")
	if errors.Is(err, errMissing) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	defer res.Body.Close()
	var meta struct {
		Tag        string  `json:"tag_name"`
		Draft      bool    `json:"draft"`
		Prerelease bool    `json:"prerelease"`
		Assets     []asset `json:"assets"`
	}
	if err = json.NewDecoder(io.LimitReader(res.Body, maxManifest)).Decode(&meta); err != nil {
		return nil, err
	}
	v, ok := strings.CutPrefix(meta.Tag, TagPrefix)
	if !ok || version(v) < 0 || meta.Draft || meta.Prerelease {
		return nil, errors.New("unexpected Windows release tag")
	}
	r := &release{assets: make(map[string]asset), url: "https://github.com/" + repo + "/releases/download/" + meta.Tag + "/", client: c}
	for _, a := range meta.Assets {
		if _, ok := r.assets[a.Name]; ok {
			return nil, fmt.Errorf("duplicate release asset %s", a.Name)
		}
		r.assets[a.Name] = a
	}
	var buf bytes.Buffer
	if err = r.fetch(ctx, ManifestName, &buf, nil); err != nil {
		return nil, err
	}
	r.raw = buf.Bytes()
	r.manifest, err = parseManifest(r.raw)
	if err != nil {
		return nil, err
	}
	if r.manifest.Build != v {
		return nil, errors.New("manifest does not match the release tag")
	}
	if !r.available(FullName) {
		return nil, errors.New("Windows release is incomplete")
	}
	return r, nil
}

func (r *release) available(name string) bool {
	a := r.assets[name]
	limit := int64(maxArchive)
	if name == ManifestName {
		limit = maxManifest
	}
	return a.Size > 0 && a.Size <= limit && strings.HasPrefix(a.Digest, "sha256:") &&
		shaPattern.MatchString(strings.TrimPrefix(a.Digest, "sha256:"))
}

func (r *release) fetch(ctx context.Context, name string, out io.Writer, progress func(int)) error {
	if !r.available(name) {
		return fmt.Errorf("missing or invalid SHA-256 metadata for %s", name)
	}
	a := r.assets[name]
	res, err := get(ctx, r.client, r.url+name)
	if err != nil {
		return err
	}
	defer res.Body.Close()
	h := sha256.New()
	w := io.MultiWriter(out, h)
	reader := io.LimitReader(res.Body, a.Size+1)
	var n int64
	last := -1
	buf := make([]byte, 128<<10)
	for {
		count, readErr := reader.Read(buf)
		if count != 0 {
			if _, err = w.Write(buf[:count]); err != nil {
				return err
			}
			n += int64(count)
			percent := int(n * 100 / a.Size)
			if progress != nil && percent != last {
				progress(percent)
				last = percent
			}
		}
		if readErr == io.EOF {
			break
		}
		if readErr != nil {
			return readErr
		}
	}
	if n != a.Size || fmt.Sprintf("sha256:%x", h.Sum(nil)) != a.Digest {
		return fmt.Errorf("size or SHA-256 mismatch for %s", name)
	}
	return nil
}
