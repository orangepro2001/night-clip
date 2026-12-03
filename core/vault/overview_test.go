package vault

import (
	"testing"
	"time"
)

func mustAdd(t *testing.T, v *Vault, e Entry) string {
	t.Helper()
	id, err := v.AddEntry(e)
	if err != nil {
		t.Fatal(err)
	}
	return id
}

func TestCategoriesCoverEveryKindOnce(t *testing.T) {
	seen := map[string]bool{}
	for _, c := range Categories() {
		if seen[c.Kind] {
			t.Fatalf("kind %q twice", c.Kind)
		}
		seen[c.Kind] = true
		if !validKind(c.Kind) {
			t.Fatalf("category %q is not a valid kind", c.Kind)
		}
		if c.Label == "" || c.Icon == "" {
			t.Fatalf("category %q has no label or icon", c.Kind)
		}
		keys := map[string]bool{}
		for _, f := range c.Fields {
			if keys[f.Key] {
				t.Fatalf("%s: field %q twice", c.Kind, f.Key)
			}
			keys[f.Key] = true
			switch f.Key {
			case KeyUsername, KeyPassword, KeyURL, KeyTOTP:
			default:
				if reserved[f.Key] || f.Key == "" {
					t.Fatalf("%s: custom field %q uses a reserved name", c.Kind, f.Key)
				}
			}
			if (f.Type == FieldPassword || f.Type == FieldPIN) && !f.Protected {
				t.Fatalf("%s: secret field %q is not protected", c.Kind, f.Key)
			}
		}
	}
	for _, k := range []string{KindLogin, KindAPIKey, KindSecret, KindNote, KindSSH} {
		if !seen[k] {
			t.Fatalf("kind %q has no category", k)
		}
	}
	// the copy is independent of the table
	cs := Categories()
	cs[0].Fields[0].Label = "changed"
	if Categories()[0].Fields[0].Label == "changed" {
		t.Fatal("Categories returned the table itself")
	}
}

func TestFavoritesOverviewAndFilter(t *testing.T) {
	v := newTestVault(t)
	a := mustAdd(t, v, Entry{Kind: KindLogin, Title: "GitHub", Password: "p1", Tags: []string{"work"}})
	b := mustAdd(t, v, Entry{Kind: KindCard, Title: "招商银行", Tags: []string{"Work", "money"}})
	mustAdd(t, v, Entry{Kind: KindNote, Title: "Note"})
	if err := v.SetFavorite(a, true); err != nil {
		t.Fatal(err)
	}
	if err := v.SetFavorite(a, true); err != nil { // no change, no error
		t.Fatal(err)
	}
	if err := v.SetFavorite("nope", true); err == nil {
		t.Fatal("unknown id accepted")
	}
	e, _ := v.Get(a)
	if !e.Favorite || e.History != 0 {
		t.Fatalf("favorite=%v history=%d (a star is not a new version)", e.Favorite, e.History)
	}
	favs, _ := v.List(Filter{Favorite: true})
	if len(favs) != 1 || favs[0].ID != a || !favs[0].Favorite {
		t.Fatalf("favorites = %+v", favs)
	}
	cards, _ := v.List(Filter{Kind: KindCard})
	if len(cards) != 1 || cards[0].ID != b {
		t.Fatalf("cards = %+v", cards)
	}
	o, err := v.Overview()
	if err != nil {
		t.Fatal(err)
	}
	if o.Total != 3 || o.Favorites != 1 || o.ByKind[KindLogin] != 1 || o.ByKind[KindCard] != 1 || o.ByKind[KindNote] != 1 {
		t.Fatalf("overview = %+v", o)
	}
	if len(o.Tags) != 2 || o.Tags[0].Name != "money" || o.Tags[1].Count != 2 {
		t.Fatalf("tags = %+v", o.Tags)
	}
	if err := v.SetFavorite(a, false); err != nil {
		t.Fatal(err)
	}
	if favs, _ := v.List(Filter{Favorite: true}); len(favs) != 0 {
		t.Fatalf("still favourite: %+v", favs)
	}
	if _, err := v.Delete(b); err != nil {
		t.Fatal(err)
	}
	if o, _ := v.Overview(); o.Total != 2 || o.Trash != 1 {
		t.Fatalf("after delete: %+v", o)
	}
}

func TestPasswordHistoryListsEarlierPasswordsNewestFirst(t *testing.T) {
	v := newTestVault(t)
	clock := time.Date(2026, 1, 1, 0, 0, 0, 0, time.UTC)
	v.now = func() time.Time { return clock }
	id := mustAdd(t, v, Entry{Kind: KindLogin, Title: "Site", Username: "u", Password: "first"})
	step := func(e Entry) {
		t.Helper()
		clock = clock.Add(time.Hour) // KeePass times have one-second resolution
		if err := v.UpdateEntry(id, e); err != nil {
			t.Fatal(err)
		}
	}
	e, _ := v.Get(id)
	e.Username = "u2" // not a password change
	step(e)
	e.Password = "second"
	step(e)
	e.Password = "third"
	step(e)
	h, err := v.PasswordHistory(id)
	if err != nil {
		t.Fatal(err)
	}
	if len(h) != 2 || h[0].Password != "second" || h[1].Password != "first" || h[0].UsedUntil < h[1].UsedUntil {
		t.Fatalf("history = %+v", h)
	}
	if _, err := v.PasswordHistory("nope"); err == nil {
		t.Fatal("unknown id accepted")
	}
}

func TestSubtitlesFollowTheCategoryAndHideSecrets(t *testing.T) {
	cases := []struct {
		e    Entry
		want string
	}{
		{Entry{Kind: KindLogin, Username: "octo"}, "octo"},
		{Entry{Kind: KindLogin, URL: "https://user@mail.example.com:443/inbox?x=1"}, "mail.example.com:443"},
		{Entry{Kind: KindCard, Fields: []Field{{Name: "卡号", Value: "6225 8812 3456 7890", Protected: true}}}, "•••• 7890"},
		{Entry{Kind: KindCard, Fields: []Field{{Name: "卡号", Value: "12", Protected: true}}}, ""},
		{Entry{Kind: KindWiFi, Fields: []Field{{Name: "网络名称", Value: "Home-5G"}}}, "Home-5G"},
		{Entry{Kind: KindServer, URL: "ssh://root@10.0.0.2"}, "10.0.0.2"},
		{Entry{Kind: KindSecret, Password: "never shown"}, ""},
		{Entry{Kind: KindNote, Notes: "body"}, ""},
		{Entry{Kind: "unknown"}, ""},
	}
	for _, c := range cases {
		if got := subtitleOf(c.e); got != c.want {
			t.Errorf("%s: subtitle %q, want %q", c.e.Kind, got, c.want)
		}
	}
}
