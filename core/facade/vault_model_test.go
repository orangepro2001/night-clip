package facade

import "testing"

func TestVaultCategoriesFavoritesOverviewAndPasswordHistory(t *testing.T) {
	n := startNode(t, "Desk", "windows")

	// the category forms are static: readable before any vault exists
	cats := n.call("vault.categories", nil)["categories"].([]any)
	kinds := map[string]bool{}
	for _, c := range cats {
		kinds[c.(map[string]any)["kind"].(string)] = true
	}
	for _, k := range []string{"login", "secret", "note", "card", "identity", "bank", "apikey", "ssh", "license", "wifi", "database", "server"} {
		if !kinds[k] {
			t.Fatalf("category %q missing", k)
		}
	}

	vcreate(t, n)
	gid := n.call("vault.group_add", map[string]any{"name": "Work"})["id"].(string)
	login := n.call("vault.add", map[string]any{"entry": map[string]any{"kind": "login", "title": "GitHub", "username": "octo", "password": "first-pw", "group_id": gid, "tags": []string{"dev"}}})["id"].(string)
	card := n.call("vault.add", map[string]any{"entry": map[string]any{"kind": "card", "title": "Visa",
		"fields": []map[string]any{{"name": "卡号", "value": "4111 1111 1111 1234", "protected": true}}}})["id"].(string)

	n.call("vault.set_favorite", map[string]any{"id": login, "favorite": true})
	if code := n.errorCode("vault.set_favorite", map[string]any{"id": "0000", "favorite": true}); code != "VAULT_NOT_FOUND" {
		t.Fatalf("unknown id: %s", code)
	}
	if g := n.call("vault.get", map[string]any{"id": login}); g["favorite"] != true {
		t.Fatalf("get = %v", g)
	}
	favs := n.call("vault.list", map[string]any{"favorite": true})["entries"].([]any)
	if len(favs) != 1 || favs[0].(map[string]any)["id"] != login {
		t.Fatalf("favourites = %v", favs)
	}
	// group_id now reaches the filter (it used to be dropped)
	inGroup := n.call("vault.list", map[string]any{"group_id": gid})["entries"].([]any)
	if len(inGroup) != 1 || inGroup[0].(map[string]any)["id"] != login {
		t.Fatalf("group filter = %v", inGroup)
	}
	cards := n.call("vault.list", map[string]any{"kind": "card"})["entries"].([]any)
	if len(cards) != 1 || cards[0].(map[string]any)["subtitle"] != "•••• 1234" {
		t.Fatalf("cards = %v", cards)
	}

	o := n.call("vault.overview", nil)
	byKind := o["by_kind"].(map[string]any)
	if o["total"].(float64) != 2 || o["favorites"].(float64) != 1 || byKind["card"].(float64) != 1 || byKind["login"].(float64) != 1 {
		t.Fatalf("overview = %v", o)
	}

	n.call("vault.patch", map[string]any{"id": login, "password": "second-pw"})
	h := n.call("vault.password_history", map[string]any{"id": login})["passwords"].([]any)
	if len(h) != 1 || h[0].(map[string]any)["password"] != "first-pw" {
		t.Fatalf("password history = %v", h)
	}
	_ = card

	n.call("vault.lock", nil)
	for _, m := range []string{"vault.overview", "vault.password_history", "vault.set_favorite"} {
		if code := n.errorCode(m, map[string]any{"id": login}); code != "VAULT_LOCKED" {
			t.Fatalf("%s while locked: %s", m, code)
		}
	}
	if len(n.call("vault.categories", nil)["categories"].([]any)) == 0 {
		t.Fatal("categories while locked")
	}
}
