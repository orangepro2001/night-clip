package vault

import "strings"

// Categories (the kinds an entry can be created as) and the fields each one offers. The core owns this table so
// that the three apps show the same forms; the shells only lay it out. Every field is an ordinary KeePass string
// field: the built-in ones (UserName, Password, URL, otp) or a custom field named by Field.Key, so KeePassXC shows
// everything. Field keys are the Chinese labels the app shows: the app is Chinese only, and the names read well in
// other KDBX clients.

// FieldType says how a shell edits and shows a field.
type FieldType string

const (
	FieldText      FieldType = "text"       // one line
	FieldMultiline FieldType = "multiline"  // several lines
	FieldPassword  FieldType = "password"   // hidden, generator offered, strength shown
	FieldPIN       FieldType = "pin"        // hidden, digits
	FieldURL       FieldType = "url"        // opened in the browser, used for autofill matching
	FieldEmail     FieldType = "email"      //
	FieldPhone     FieldType = "phone"      //
	FieldDate      FieldType = "date"       // YYYY-MM-DD
	FieldMonthYear FieldType = "month_year" // MM/YYYY (card expiry)
	FieldTOTP      FieldType = "totp"       // otpauth:// URI or base32 secret; shows the current code
	FieldNumber    FieldType = "number"     // digits (card number, account number): shown grouped
)

// Built-in KeePass fields a template can use through Key.
const (
	KeyUsername = "username"
	KeyPassword = "password"
	KeyURL      = "url"
	KeyTOTP     = "totp"
)

// TemplateField is one field of a category's form.
type TemplateField struct {
	Key       string    `json:"key"`       // "username" / "password" / "url" / "totp", or the custom field name
	Label     string    `json:"label"`     // what the form shows
	Type      FieldType `json:"type"`      //
	Protected bool      `json:"protected"` // stored as a protected (memory-encrypted, masked) value
	Section   string    `json:"section"`   // heading the field is grouped under; "" = the first block
}

// Category is one kind an entry can be created as.
type Category struct {
	Kind   string          `json:"kind"`
	Label  string          `json:"label"`
	Icon   string          `json:"icon"` // a stable icon name the shells map to their icon set
	Fields []TemplateField `json:"fields"`
	// Subtitle is the field shown under the title in lists ("" = none).
	Subtitle string `json:"subtitle"`
	// Notes says whether the form shows the notes box (always true except where the note is the content).
	Notes bool `json:"notes"`
}

// Entry kinds added with the categories. login, apikey, secret, note and ssh are in model.go.
const (
	KindCard     = "card"
	KindIdentity = "identity"
	KindBank     = "bank"
	KindWiFi     = "wifi"
	KindLicense  = "license"
	KindDatabase = "database"
	KindServer   = "server"
)

func custom(label string, t FieldType, section string) TemplateField {
	return TemplateField{Key: label, Label: label, Type: t, Protected: t == FieldPassword || t == FieldPIN, Section: section}
}

var categories = []Category{
	{Kind: KindLogin, Label: "登录", Icon: "login", Subtitle: KeyUsername, Notes: true, Fields: []TemplateField{
		{Key: KeyUsername, Label: "用户名", Type: FieldText},
		{Key: KeyPassword, Label: "密码", Type: FieldPassword, Protected: true},
		{Key: KeyURL, Label: "网址", Type: FieldURL},
		{Key: KeyTOTP, Label: "一次性密码", Type: FieldTOTP, Protected: true},
	}},
	{Kind: KindSecret, Label: "密码", Icon: "password", Notes: true, Fields: []TemplateField{
		{Key: KeyPassword, Label: "密码", Type: FieldPassword, Protected: true},
	}},
	{Kind: KindNote, Label: "安全笔记", Icon: "note", Notes: true, Fields: []TemplateField{}},
	{Kind: KindCard, Label: "信用卡", Icon: "card", Subtitle: "卡号", Notes: true, Fields: []TemplateField{
		custom("持卡人", FieldText, ""),
		{Key: "卡号", Label: "卡号", Type: FieldNumber, Protected: true},
		custom("有效期", FieldMonthYear, ""),
		{Key: "安全码", Label: "安全码", Type: FieldPIN, Protected: true},
		custom("发卡行", FieldText, ""),
		{Key: KeyPassword, Label: "交易密码", Type: FieldPIN, Protected: true},
		custom("卡片类型", FieldText, "更多"),
		custom("客服电话", FieldPhone, "更多"),
	}},
	{Kind: KindIdentity, Label: "身份", Icon: "identity", Subtitle: "姓名", Notes: true, Fields: []TemplateField{
		custom("姓名", FieldText, ""),
		custom("性别", FieldText, ""),
		custom("出生日期", FieldDate, ""),
		{Key: "证件号码", Label: "证件号码", Type: FieldText, Protected: true},
		custom("电话", FieldPhone, "联系方式"),
		custom("邮箱", FieldEmail, "联系方式"),
		custom("地址", FieldMultiline, "联系方式"),
	}},
	{Kind: KindBank, Label: "银行账户", Icon: "bank", Subtitle: "银行", Notes: true, Fields: []TemplateField{
		custom("银行", FieldText, ""),
		custom("户名", FieldText, ""),
		{Key: "账号", Label: "账号", Type: FieldNumber, Protected: true},
		custom("开户行", FieldText, ""),
		{Key: KeyPassword, Label: "密码", Type: FieldPIN, Protected: true},
		custom("SWIFT", FieldText, "更多"),
		custom("客服电话", FieldPhone, "更多"),
	}},
	{Kind: KindAPIKey, Label: "API 凭据", Icon: "apikey", Subtitle: KeyUsername, Notes: true, Fields: []TemplateField{
		{Key: KeyUsername, Label: "Key ID", Type: FieldText},
		{Key: KeyPassword, Label: "密钥", Type: FieldPassword, Protected: true},
		{Key: KeyURL, Label: "接口地址", Type: FieldURL},
		custom("环境", FieldText, "更多"),
		custom("到期日期", FieldDate, "更多"),
	}},
	{Kind: KindSSH, Label: "SSH 密钥", Icon: "ssh", Notes: true, Fields: []TemplateField{}},
	{Kind: KindLicense, Label: "软件许可", Icon: "license", Subtitle: "产品", Notes: true, Fields: []TemplateField{
		custom("产品", FieldText, ""),
		custom("版本", FieldText, ""),
		{Key: KeyPassword, Label: "许可证密钥", Type: FieldPassword, Protected: true},
		custom("授权给", FieldText, ""),
		custom("注册邮箱", FieldEmail, ""),
		custom("购买日期", FieldDate, "更多"),
		{Key: KeyURL, Label: "下载地址", Type: FieldURL, Section: "更多"},
	}},
	{Kind: KindWiFi, Label: "Wi-Fi", Icon: "wifi", Subtitle: "网络名称", Notes: true, Fields: []TemplateField{
		custom("网络名称", FieldText, ""),
		{Key: KeyPassword, Label: "密码", Type: FieldPassword, Protected: true},
		custom("加密方式", FieldText, ""),
	}},
	{Kind: KindDatabase, Label: "数据库", Icon: "database", Subtitle: KeyUsername, Notes: true, Fields: []TemplateField{
		custom("类型", FieldText, ""),
		custom("主机", FieldText, ""),
		custom("端口", FieldNumber, ""),
		custom("数据库", FieldText, ""),
		{Key: KeyUsername, Label: "用户名", Type: FieldText},
		{Key: KeyPassword, Label: "密码", Type: FieldPassword, Protected: true},
	}},
	{Kind: KindServer, Label: "服务器", Icon: "server", Subtitle: KeyURL, Notes: true, Fields: []TemplateField{
		{Key: KeyURL, Label: "地址", Type: FieldURL},
		{Key: KeyUsername, Label: "用户名", Type: FieldText},
		{Key: KeyPassword, Label: "密码", Type: FieldPassword, Protected: true},
		custom("管理后台", FieldURL, "更多"),
	}},
}

// Categories returns the category table (a copy).
func Categories() []Category {
	out := make([]Category, len(categories))
	for i, c := range categories {
		c.Fields = append([]TemplateField{}, c.Fields...)
		out[i] = c
	}
	return out
}

// CategoryOf returns the category of a kind; ok is false for an unknown kind.
func CategoryOf(kind string) (Category, bool) {
	for _, c := range categories {
		if c.Kind == kind {
			return c, true
		}
	}
	return Category{}, false
}

// subtitleOf is the list line under an entry's title, from its category's Subtitle field. A protected number
// (card or account number) shows only its last four digits; nothing else secret is ever used.
func subtitleOf(e Entry) string {
	c, ok := CategoryOf(e.Kind)
	if !ok || c.Subtitle == "" {
		return ""
	}
	switch c.Subtitle {
	case KeyUsername:
		if e.Username != "" {
			return e.Username
		}
		return hostOf(e.URL)
	case KeyURL:
		return hostOf(e.URL)
	case KeyPassword, KeyTOTP:
		return ""
	}
	for _, f := range e.Fields {
		if f.Name != c.Subtitle || f.Value == "" {
			continue
		}
		if !f.Protected {
			return f.Value
		}
		var digits []rune
		for _, r := range f.Value {
			if r >= '0' && r <= '9' {
				digits = append(digits, r)
			}
		}
		if len(digits) < 4 {
			return ""
		}
		return "•••• " + string(digits[len(digits)-4:])
	}
	return ""
}

// hostOf is the host part of an address ("https://mail.example.com/x" -> "mail.example.com"), or the text as
// given when it has no scheme.
func hostOf(raw string) string {
	s := strings.TrimSpace(raw)
	if i := strings.Index(s, "://"); i >= 0 {
		s = s[i+3:]
	}
	if i := strings.IndexAny(s, "/?#"); i >= 0 {
		s = s[:i]
	}
	if i := strings.LastIndex(s, "@"); i >= 0 {
		s = s[i+1:]
	}
	return s
}
