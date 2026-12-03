package vault

import (
	"sort"
	"strings"
)

// cdFavorite marks an entry the user starred ("1"). Kept in CustomData, so it travels with the entry through
// merges (the newer entry wins as a whole) and KeePassXC keeps it.
const cdFavorite = cdPrefix + "Favorite"

func isFavorite(le *libEntry) bool { return getCustom(le, cdFavorite) == "1" }

// SetFavorite stars or un-stars an entry. It changes the entry's modification time (so a merge carries the
// change to other copies of the vault) but keeps no history version: nothing the user typed changed.
func (v *Vault) SetFavorite(id string, favorite bool) error {
	v.mu.Lock()
	defer v.mu.Unlock()
	if err := v.usable(); err != nil {
		return err
	}
	le, _, _, trash := v.findEntry(id)
	if le == nil || trash {
		return ErrNotFound
	}
	if isFavorite(le) == favorite {
		return nil
	}
	if favorite {
		setCustom(le, cdFavorite, "1")
	} else {
		delCustom(le, cdFavorite)
	}
	v.touch(le)
	return v.commit("favorite")
}

// TagCount is one tag and how many live entries carry it.
type TagCount struct {
	Name  string `json:"name"`
	Count int    `json:"count"`
}

// Overview is what a home screen needs: counts per category, favourites, tags and the trash.
type Overview struct {
	Total     int            `json:"total"`
	Favorites int            `json:"favorites"`
	ByKind    map[string]int `json:"by_kind"`
	Tags      []TagCount     `json:"tags"`
	Trash     int            `json:"trash"`
}

// Overview counts the live entries (the recycle bin separately).
func (v *Vault) Overview() (Overview, error) {
	v.mu.Lock()
	defer v.mu.Unlock()
	if err := v.usable(); err != nil {
		return Overview{}, err
	}
	o := Overview{ByKind: map[string]int{}, Tags: []TagCount{}}
	tags := map[string]*TagCount{}
	walk(v.db, func(le *libEntry, gid string, trash bool) {
		if trash {
			o.Trash++
			return
		}
		o.Total++
		o.ByKind[entryKind(le)]++
		if isFavorite(le) {
			o.Favorites++
		}
		for _, t := range splitTags(le.Tags) {
			k := strings.ToLower(t)
			if tags[k] == nil {
				tags[k] = &TagCount{Name: t}
			}
			tags[k].Count++
		}
	}, nil)
	for _, t := range tags {
		o.Tags = append(o.Tags, *t)
	}
	sort.Slice(o.Tags, func(i, j int) bool { return strings.ToLower(o.Tags[i].Name) < strings.ToLower(o.Tags[j].Name) })
	return o, nil
}

// PasswordChange is a password an entry had before, and until when.
type PasswordChange struct {
	Password string `json:"password"`
	// UsedUntil is when the entry got a different password (Unix seconds).
	UsedUntil int64 `json:"used_until"`
}

// PasswordHistory lists the passwords an entry had before its current one, newest first, from the KeePass
// history of the entry. Versions that did not change the password are skipped. It hands out secrets: the
// caller must treat it like reveal.
func (v *Vault) PasswordHistory(id string) ([]PasswordChange, error) {
	v.mu.Lock()
	defer v.mu.Unlock()
	if err := v.usable(); err != nil {
		return nil, err
	}
	le, _, _, _ := v.findEntry(id)
	if le == nil {
		return nil, ErrNotFound
	}
	// oldest first: every history version, then the current entry
	var versions []*libEntry
	if len(le.Histories) > 0 {
		for i := range le.Histories[0].Entries {
			versions = append(versions, &le.Histories[0].Entries[i])
		}
	}
	sort.SliceStable(versions, func(i, j int) bool {
		return unix(versions[i].Times.LastModificationTime) < unix(versions[j].Times.LastModificationTime)
	})
	versions = append(versions, le)
	out := []PasswordChange{}
	for i := 0; i+1 < len(versions); i++ {
		old, next := entryGet(versions[i], fPassword), entryGet(versions[i+1], fPassword)
		if old == "" || old == next {
			continue
		}
		out = append(out, PasswordChange{Password: old, UsedUntil: unix(versions[i+1].Times.LastModificationTime)})
	}
	// newest first, and one row per distinct password (the latest time it was replaced)
	seen := map[string]bool{}
	res := []PasswordChange{}
	for i := len(out) - 1; i >= 0; i-- {
		if seen[out[i].Password] || out[i].Password == entryGet(le, fPassword) {
			continue
		}
		seen[out[i].Password] = true
		res = append(res, out[i])
	}
	return res, nil
}
