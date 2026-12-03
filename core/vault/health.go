package vault

import (
	"crypto/sha256"
	"encoding/hex"
	"net"
	"sort"
	"strings"
)

// Issue is one entry in a health report.
type Issue struct {
	ID    string `json:"id"`
	Title string `json:"title"`
	Info  string `json:"info,omitempty"` // for weak: the strength label; for reused: how many share it
}

// Health is the local password health report (the "Watchtower" screen). Nothing leaves the device: strength
// is estimated here, reuse is found by comparing hashes in memory, there is no breach lookup.
type Health struct {
	Weak     []Issue `json:"weak"`
	Reused   []Issue `json:"reused"`
	Old      []Issue `json:"old"`      // password unchanged for more than a year
	Expired  []Issue `json:"expired"`  // past the expiry date
	Expiring []Issue `json:"expiring"` // expires within the next 30 days; Info = days left
	Insecure []Issue `json:"insecure"` // a login whose address is plain http:// on the internet
	NoTOTP   int     `json:"without_totp"`
	Total    int     `json:"total"`
	// Score is 0-100: the share of checked entries without a problem (100 when there is nothing to check).
	Score int `json:"score"`
}

const (
	oldAfterSeconds     = 365 * 24 * 3600
	expiringSoonSeconds = 30 * 24 * 3600
)

// insecureURL reports a plain-http address on the internet. Local addresses (localhost, private ranges, a
// .local or .lan name) are routers and dev servers that often have no TLS; they are not flagged.
func insecureURL(raw string) bool {
	s := strings.ToLower(strings.TrimSpace(raw))
	if !strings.HasPrefix(s, "http://") {
		return false
	}
	host := hostOf(s)
	if h, _, err := net.SplitHostPort(host); err == nil {
		host = h
	}
	host = strings.Trim(host, "[]")
	if host == "" || host == "localhost" || strings.HasSuffix(host, ".local") || strings.HasSuffix(host, ".lan") ||
		strings.HasSuffix(host, ".localhost") || strings.HasSuffix(host, ".internal") {
		return false
	}
	if ip := net.ParseIP(host); ip != nil {
		return !(ip.IsLoopback() || ip.IsPrivate() || ip.IsLinkLocalUnicast())
	}
	return true
}

// Health analyses every entry that holds a password (notes are skipped, the recycle bin too).
func (v *Vault) Health() (Health, error) {
	v.mu.Lock()
	defer v.mu.Unlock()
	if err := v.usable(); err != nil {
		return Health{}, err
	}
	now := v.now().Unix()
	h := Health{Weak: []Issue{}, Reused: []Issue{}, Old: []Issue{}, Expired: []Issue{}, Expiring: []Issue{}, Insecure: []Issue{}}
	bad := map[string]bool{}
	byHash := map[string][]Issue{}
	walk(v.db, func(le *libEntry, gid string, trash bool) {
		if trash {
			return
		}
		e := fromLib(v.db, le, gid, trash)
		if e.Kind == KindNote || e.Kind == KindSSH {
			return
		}
		h.Total++
		if e.ExpiresAt > 0 && e.ExpiresAt < now {
			h.Expired = append(h.Expired, Issue{ID: e.ID, Title: e.Title})
			bad[e.ID] = true
		} else if e.ExpiresAt > 0 && e.ExpiresAt-now < expiringSoonSeconds {
			h.Expiring = append(h.Expiring, Issue{ID: e.ID, Title: e.Title, Info: itoa(int((e.ExpiresAt - now) / 86400))})
		}
		if e.Kind == KindLogin && insecureURL(e.URL) {
			h.Insecure = append(h.Insecure, Issue{ID: e.ID, Title: e.Title})
			bad[e.ID] = true
		}
		if e.Password == "" {
			return
		}
		if e.TOTP == "" && e.Kind == KindLogin {
			h.NoTOTP++
		}
		if s := Strength(e.Password); s.Label == "very_weak" || s.Label == "weak" {
			h.Weak = append(h.Weak, Issue{ID: e.ID, Title: e.Title, Info: s.Label})
			bad[e.ID] = true
		}
		if now-e.ModifiedAt > oldAfterSeconds {
			h.Old = append(h.Old, Issue{ID: e.ID, Title: e.Title})
		}
		sum := sha256.Sum256([]byte(e.Password))
		k := hex.EncodeToString(sum[:])
		byHash[k] = append(byHash[k], Issue{ID: e.ID, Title: e.Title})
	}, nil)
	for _, group := range byHash {
		if len(group) > 1 {
			for _, is := range group {
				is.Info = itoa(len(group))
				h.Reused = append(h.Reused, is)
				bad[is.ID] = true
			}
		}
	}
	for _, l := range [][]Issue{h.Weak, h.Reused, h.Old, h.Expired, h.Expiring, h.Insecure} {
		sort.Slice(l, func(i, j int) bool { return strings.ToLower(l[i].Title) < strings.ToLower(l[j].Title) })
	}
	h.Score = 100
	if h.Total > 0 {
		h.Score = (h.Total - len(bad)) * 100 / h.Total
	}
	return h, nil
}

func itoa(n int) string {
	if n == 0 {
		return "0"
	}
	var b []byte
	for ; n > 0; n /= 10 {
		b = append([]byte{byte('0' + n%10)}, b...)
	}
	return string(b)
}
