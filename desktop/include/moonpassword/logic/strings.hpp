#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace moonpassword::core {
struct SshUse;
}

namespace moonpassword::logic::strings {

inline constexpr std::string_view kAppName = "MoonPassword";

// ---- navigation / window --------------------------------------------------------
inline constexpr std::string_view kNavVault = "密码库";
inline constexpr std::string_view kNavGroupSystem = "系统";
inline constexpr std::string_view kNavSettings = "设置";
inline constexpr std::string_view kNavDiagnostics = "诊断";
inline constexpr std::string_view kStatusStarting = "正在启动核心…";
inline constexpr std::string_view kStatusFailed = "核心启动失败";
inline constexpr std::string_view kStillRunningTitle = "MoonPassword 仍在运行";
inline constexpr std::string_view kStillRunningText = "窗口已隐藏到托盘，右键托盘图标可退出。";
inline constexpr std::string_view kCoreNotRunningBanner =
    "核心没有运行：密码库暂时不可用。请重启 MoonPassword；仍然不行的话，诊断页有日志文件夹。";
inline constexpr std::string_view kBannerDiagnose = "打开诊断";
inline constexpr std::string_view kBannerNotNow = "暂不";
inline constexpr std::string_view kFooterUnlocked = "密码库已解锁";
inline constexpr std::string_view kFooterLocked = "密码库已锁定";

// ---- tray -----------------------------------------------------------------------
inline constexpr std::string_view kTrayOpen = "打开 MoonPassword";
inline constexpr std::string_view kTrayLockVault = "锁定密码库";
inline constexpr std::string_view kTrayAutoStart = "开机自启";
inline constexpr std::string_view kTrayCheckUpdate = "检查更新";
inline constexpr std::string_view kTrayExit = "退出";
inline constexpr std::string_view kTrayTipLocked = "MoonPassword：密码库已锁定";
inline constexpr std::string_view kTrayTipUnlocked = "MoonPassword：密码库已解锁";
inline constexpr std::string_view kTrayTipWarning = "MoonPassword：需要注意";

// ---- common buttons & misc ------------------------------------------------------
inline constexpr std::string_view kBtnCopy = "复制";
inline constexpr std::string_view kBtnClear = "清空";
inline constexpr std::string_view kBtnReveal = "显示";
inline constexpr std::string_view kBtnHide = "隐藏";
inline constexpr std::string_view kBtnCancel = "取消";
inline constexpr std::string_view kBtnDiscard = "放弃";
inline constexpr std::string_view kBtnOk = "确定";
inline constexpr std::string_view kBtnConfirm = "确认";
inline constexpr std::string_view kBtnYes = "是";
inline constexpr std::string_view kBtnNo = "否";
inline constexpr std::string_view kBtnClose = "关闭";
inline constexpr std::string_view kBtnDone = "完成";
inline constexpr std::string_view kBtnRefresh = "刷新";
inline constexpr std::string_view kBtnRename = "重命名";
inline constexpr std::string_view kBtnBrowse = "浏览…";
inline constexpr std::string_view kConfirmTitle = "请确认";
inline constexpr std::string_view kErrorTitle = "出错了";
inline constexpr std::string_view kUnknown = "未知";
inline constexpr std::string_view kDash = "—";
inline constexpr std::string_view kWorking = "请稍候…";
inline constexpr std::string_view kCopiedPlain = "内容已复制";
inline constexpr std::string_view kApplyFailed =
    "无法写入剪贴板（可能被其他程序占用），请稍后重试。";

// ---- common vault labels --------------------------------------------------------
inline constexpr std::string_view kUntitled = "（无标题）";
inline constexpr std::string_view kLabelTitle = "标题";
inline constexpr std::string_view kLabelUsername = "用户名";
inline constexpr std::string_view kLabelPassword = "密码";
inline constexpr std::string_view kLabelUrl = "网址";
inline constexpr std::string_view kLabelServiceUrl = "服务 / 接口地址";
inline constexpr std::string_view kLabelApiKeyValue = "密钥（API Key / Token）";
inline constexpr std::string_view kLabelSecretValue = "机密内容";
inline constexpr std::string_view kLabelNotes = "备注";
inline constexpr std::string_view kLabelTotp = "一次性验证码（TOTP）";
inline constexpr std::string_view kLabelTags = "标签（用逗号分隔）";
inline constexpr std::string_view kLabelTagsShort = "标签";
inline constexpr std::string_view kLabelExpiry = "到期日期";
inline constexpr std::string_view kLabelGroup = "分组";
inline constexpr std::string_view kLabelKind = "类型";
inline constexpr std::string_view kLabelCustomFields = "自定义字段";
inline constexpr std::string_view kLabelMasterPassword = "主密码";
inline constexpr std::string_view kLabelConfirmPassword = "再输入一次";
inline constexpr std::string_view kLabelKeyFile = "密钥文件（可选）";
inline constexpr std::string_view kLabelKdf = "加密强度";
inline constexpr std::string_view kInTrashLabel = "回收站中";

// ---- entry kinds ----------------------------------------------------------------
inline constexpr std::string_view kKindLogin = "登录";
inline constexpr std::string_view kKindApiKey = "API 凭据";
inline constexpr std::string_view kKindSecret = "密码";
inline constexpr std::string_view kKindNote = "安全笔记";
inline constexpr std::string_view kKindSsh = "SSH 密钥";
inline constexpr std::string_view kKindCard = "信用卡";
inline constexpr std::string_view kKindIdentity = "身份";
inline constexpr std::string_view kKindBank = "银行账户";
inline constexpr std::string_view kKindLicense = "软件许可";
inline constexpr std::string_view kKindWifi = "Wi-Fi";
inline constexpr std::string_view kKindDatabase = "数据库";
inline constexpr std::string_view kKindServer = "服务器";

// ---- strength -------------------------------------------------------------------
inline constexpr std::string_view kStrengthVeryWeak = "非常弱";
inline constexpr std::string_view kStrengthWeak = "弱";
inline constexpr std::string_view kStrengthFair = "一般";
inline constexpr std::string_view kStrengthGood = "较强";
inline constexpr std::string_view kStrengthStrong = "很强";
std::string strength_bits(int bits);

// ---- key file -------------------------------------------------------------------
inline constexpr std::string_view kBtnPickKeyFile = "选择密钥文件…";
inline constexpr std::string_view kBtnNoKeyFile = "不使用";
inline constexpr std::string_view kKeyFileNone = "未选择密钥文件";
inline constexpr std::string_view kKeyFileEmpty = "密钥文件是空的。";
inline constexpr std::string_view kKeyFileTooBig = "密钥文件太大（上限 1 MiB）。";
inline constexpr std::string_view kKeyFileMissing = "找不到这个密钥文件。";
inline constexpr std::string_view kKeyFileUnreadable = "无法读取这个密钥文件。";
inline constexpr std::string_view kKeyFileRequiredNote =
    "如果选择了密钥文件，以后每次解锁都需要同一个文件；丢失它同样会让密码库永远无法打开。";
std::string key_file_chosen(std::string_view name);

// ---- locked / create screens ----------------------------------------------------
inline constexpr std::string_view kLockedTitle = "密码库已锁定";
inline constexpr std::string_view kLockedHint =
    "输入主密码解锁。主密码只在这台电脑上用来解开加密文件，不会发送给任何设备。";
inline constexpr std::string_view kBtnUnlock = "解锁";
inline constexpr std::string_view kUnlocking = "正在解锁…（密钥派生可能需要几秒钟）";
std::string unlock_wait(int seconds);
inline constexpr std::string_view kLockedIdle = "密码库因长时间没有操作已自动锁定。";
inline constexpr std::string_view kLockedSession = "因为锁屏、睡眠或切换用户，密码库已自动锁定。";
inline constexpr std::string_view kLockedOther = "密码库已锁定。";
inline constexpr std::string_view kUnlockSlowDevice =
    "这台电脑解锁较慢。可以在“设置”里改用较低的加密强度（更改主密码时选择）。";

inline constexpr std::string_view kCreateTitle = "创建密码库";
inline constexpr std::string_view kCreateIntro =
    "密码库保存在这台电脑上，使用标准的 KDBX 4 格式加密，KeePassXC 等软件也能打开。";
inline constexpr std::string_view kCreateWarningTitle = "请务必记住主密码";
inline constexpr std::string_view kCreateWarningText =
    "主密码不会保存在任何地方，也没有“找回密码”功能。\n"
    "如果忘记主密码（以及你选用的密钥文件），密码库里的所有内容将永远无法打开，开发者和本程序都帮不"
    "上忙。\n"
    "建议创建后立刻导出一份加密备份，并把主密码记在安全的地方。";
inline constexpr std::string_view kCreateEmptyPassword = "请输入密码。";
inline constexpr std::string_view kCreateMismatch = "两次输入的密码不一致。";
inline constexpr std::string_view kCreateWeakWarning =
    "这个密码比较弱，仍然可以使用，但建议换一个更长、更随机的密码。";
inline constexpr std::string_view kCreateAdvanced = "高级选项";
inline constexpr std::string_view kKdfLow = "低（32 MiB，适合很旧的电脑）";
inline constexpr std::string_view kKdfStandard = "标准（64 MiB，推荐）";
inline constexpr std::string_view kKdfHigh = "高（128 MiB，更抗破解但更慢）";
inline constexpr std::string_view kBtnCreateVault = "创建密码库";
inline constexpr std::string_view kCreating = "正在创建…";
inline constexpr std::string_view kCreateDoneTitle = "密码库已创建";
inline constexpr std::string_view kCreateBackupPrompt =
    "现在导出一份加密备份吧：万一这台电脑出问题，凭备份文件和主密码仍能恢复全部内容。\n"
    "备份文件用你另外设定的密码加密。";
inline constexpr std::string_view kBtnBackupExportNow = "现在导出备份…";
inline constexpr std::string_view kBtnSkipForNow = "暂时跳过";

// ---- vault main page ------------------------------------------------------------
inline constexpr std::string_view kBtnNewEntry = "新建";
inline constexpr std::string_view kBtnEditEntry = "编辑";
inline constexpr std::string_view kBtnDeleteEntry = "删除";
inline constexpr std::string_view kBtnDeletePermanent = "永久删除";
inline constexpr std::string_view kBtnViewEntry = "查看";
inline constexpr std::string_view kBtnRestoreEntry = "还原";
inline constexpr std::string_view kBtnEmptyTrash = "清空回收站";
inline constexpr std::string_view kBtnLockNow = "立即锁定";
inline constexpr std::string_view kBtnHealth = "健康报告";
inline constexpr std::string_view kBtnBackups = "备份与恢复";
inline constexpr std::string_view kBtnMore = "更多";
inline constexpr std::string_view kBtnImport = "导入…";
inline constexpr std::string_view kBtnExport = "导出…";
inline constexpr std::string_view kBtnChangeMaster = "更改主密码…";
inline constexpr std::string_view kBtnVaultSettings = "密码库设置…";
inline constexpr std::string_view kBtnMoveGroup = "移动到分组…";
inline constexpr std::string_view kFilterAll = "全部";
inline constexpr std::string_view kFilterFavorites = "收藏";
inline constexpr std::string_view kFilterExpiring = "即将到期";
inline constexpr std::string_view kFilterTrash = "回收站";
inline constexpr std::string_view kCategoriesTitle = "类别";
inline constexpr std::string_view kGroupsTitle = "分组";
inline constexpr std::string_view kTagsFilterTitle = "标签";
inline constexpr std::string_view kGroupRoot = "（顶层）";
inline constexpr std::string_view kBtnNewGroup = "新建分组";
inline constexpr std::string_view kBtnRenameGroup = "重命名";
inline constexpr std::string_view kBtnDeleteGroup = "删除分组";
inline constexpr std::string_view kGroupNamePrompt = "分组名称：";
inline constexpr std::string_view kGroupNameInvalid = "分组名称不能为空、过长或包含换行。";
inline constexpr std::string_view kGroupDeleteHint =
    "只能删除空分组。请先把里面的条目删除（进入回收站）。";
inline constexpr std::string_view kSearchHint = "搜索标题、用户名、网址、备注…";
std::string vault_count(int n);
inline constexpr std::string_view kVaultEmpty = "这里还没有条目。点击“新建”添加第一个。";
inline constexpr std::string_view kVaultNoMatches = "没有找到匹配的条目。";
inline constexpr std::string_view kVaultTrashEmpty = "回收站是空的。";
inline constexpr std::string_view kBadgeTotp = "验证码";
inline constexpr std::string_view kBadgeExpired = "已过期";
inline constexpr std::string_view kBadgeExpiring = "即将到期";
inline constexpr std::string_view kVaultLoading = "正在读取密码库…";
inline constexpr std::string_view kVaultNotRunning = "核心还没有启动。";

// ---- detail pane ----------------------------------------------------------------
inline constexpr std::string_view kDetailEmptyTitle = "未选择条目";
inline constexpr std::string_view kDetailEmpty = "在左边选择一个条目查看详情";
inline constexpr std::string_view kBtnOpenUrl = "打开";
inline constexpr std::string_view kBtnCopyField = "复制";
inline constexpr std::string_view kBtnFavoriteAdd = "设为收藏";
inline constexpr std::string_view kBtnFavoriteRemove = "取消收藏";
inline constexpr std::string_view kTotpTitle = "一次性验证码";
inline constexpr std::string_view kTotpPaused = "已暂停刷新（一段时间没有操作）。动一下鼠标继续。";
inline constexpr std::string_view kLabelCreated = "创建时间";
inline constexpr std::string_view kLabelModified = "修改时间";
inline constexpr std::string_view kLabelExpiresAt = "到期时间";
inline constexpr std::string_view kLabelStrength = "密码强度";
inline constexpr std::string_view kHistoryTitle = "历史版本";
inline constexpr std::string_view kPasswordHistoryTitle = "密码历史";
inline constexpr std::string_view kBtnRestoreVersion = "恢复到此版本";
inline constexpr std::string_view kHistoryRestoreConfirm =
    "把这个旧版本恢复为当前内容？当前内容会保存进历史。";
inline constexpr std::string_view kHistoryRestored = "已恢复到旧版本";
inline constexpr std::string_view kAttachmentsTitle = "附件";
inline constexpr std::string_view kAttachmentsNone = "没有附件";
inline constexpr std::string_view kBtnAddAttachment = "添加附件…";
inline constexpr std::string_view kBtnSaveAttachment = "另存为…";
inline constexpr std::string_view kBtnRemoveAttachment = "移除";
inline constexpr std::string_view kAttachTooBig = "附件太大（单个文件上限 5 MiB）。";
inline constexpr std::string_view kAttachRemoveConfirm = "从这个条目移除附件？";
inline constexpr std::string_view kAttachSaved = "附件已保存";
inline constexpr std::string_view kUrlNotOpened = "只能打开 http 或 https 开头的网址。";
std::string copied(std::string_view label, int clear_seconds);
inline constexpr std::string_view kClipboardClearedByTimer = "剪贴板上的机密已清除";
inline constexpr std::string_view kClipboardCopyFailed =
    "无法写入剪贴板（可能被其他程序占用），请稍后重试。";

// ---- entry actions / editor -----------------------------------------------------
inline constexpr std::string_view kDeleteToTrashConfirm =
    "把这个条目移入回收站？之后还可以从回收站还原。";
inline constexpr std::string_view kDeletePermanentConfirm =
    "永久删除这个条目？这无法撤销（只有备份里还留有旧文件）。";
std::string empty_trash_confirm(int n);
inline constexpr std::string_view kTrashAlreadyEmpty = "回收站已经是空的。";
std::string trash_emptied(int n);
inline constexpr std::string_view kEntryMovedToTrash = "已移入回收站";
inline constexpr std::string_view kEntryDeleted = "已永久删除";
inline constexpr std::string_view kEntryRestored = "已还原";
inline constexpr std::string_view kEntrySaved = "已保存";
inline constexpr std::string_view kEntryChoose = "请先选择一个条目。";
inline constexpr std::string_view kVaultLockedToast = "密码库已锁定";

inline constexpr std::string_view kEditorNewTitle = "新建条目";
inline constexpr std::string_view kEditorEditTitle = "编辑条目";
inline constexpr std::string_view kBtnSave = "保存";
inline constexpr std::string_view kBtnGenerate = "生成…";
inline constexpr std::string_view kBtnShowPassword = "显示";
inline constexpr std::string_view kBtnHidePassword = "隐藏";
inline constexpr std::string_view kBtnAddField = "添加字段";
inline constexpr std::string_view kBtnRemove = "移除";
inline constexpr std::string_view kFieldName = "名称";
inline constexpr std::string_view kFieldValue = "值";
inline constexpr std::string_view kFieldProtected = "保护（遮盖）";
inline constexpr std::string_view kFieldSuggestionHint = "常用字段：";
inline constexpr std::string_view kEditorLoading = "正在读取条目…";
inline constexpr std::string_view kDiscardChangesTitle = "放弃修改？";
inline constexpr std::string_view kDiscardChangesText = "这个条目有尚未保存的修改，确定放弃吗？";
inline constexpr std::string_view kValTitleRequired = "请填写标题。";
std::string val_too_large(std::string_view label);
inline constexpr std::string_view kValTooMany = "字段或标签太多（各最多 100 个）。";
std::string val_field_name(std::string_view name);
std::string val_field_duplicate(std::string_view name);
inline constexpr std::string_view kValUrlNotWeb =
    "这个网址不是 http 或 https 开头，将无法用“打开”按钮打开（仍可保存）。";
inline constexpr std::string_view kValTotpFormat =
    "验证码密钥看起来不像 otpauth:// 链接或 Base32 密钥（仍可保存）。";
inline constexpr std::string_view kValDateFormat = "日期格式应为 YYYY-MM-DD（仍可保存）。";
inline constexpr std::string_view kValMonthYearFormat = "有效期格式应为 MM/YYYY（仍可保存）。";

// ---- generator ------------------------------------------------------------------
inline constexpr std::string_view kGeneratorTitle = "生成密码";
inline constexpr std::string_view kGenModePassword = "随机密码";
inline constexpr std::string_view kGenModePassphrase = "口令短语";
std::string gen_length(int n);
inline constexpr std::string_view kGenLower = "小写字母";
inline constexpr std::string_view kGenUpper = "大写字母";
inline constexpr std::string_view kGenDigits = "数字";
inline constexpr std::string_view kGenSymbols = "符号";
inline constexpr std::string_view kGenAmbiguous = "避免易混淆字符（0 O o 1 l I |）";
std::string gen_words(int n);
inline constexpr std::string_view kGenSeparator = "分隔符";
inline constexpr std::string_view kGenCapitalize = "首字母大写";
inline constexpr std::string_view kGenAddNumber = "加一个数字";
inline constexpr std::string_view kBtnRegenerate = "重新生成";
inline constexpr std::string_view kBtnUsePassword = "使用";

// ---- health ---------------------------------------------------------------------
inline constexpr std::string_view kHealthTitle = "密码健康报告";
inline constexpr std::string_view kHealthNote =
    "所有检查都只在本机完成，不联网，也不会查询泄露库。回收站、笔记和 SSH 密钥不计入。";
inline constexpr std::string_view kHealthWeak = "弱密码";
inline constexpr std::string_view kHealthWeakHint = "容易被猜到或穷举，建议换成生成器产生的密码。";
inline constexpr std::string_view kHealthReused = "重复使用的密码";
inline constexpr std::string_view kHealthReusedHint =
    "一个网站泄露后，其他用同一密码的账号都有风险。";
inline constexpr std::string_view kHealthOld = "很久没有修改";
inline constexpr std::string_view kHealthOldHint = "条目超过一年没有修改，考虑更新一下。";
inline constexpr std::string_view kHealthExpired = "已过期";
inline constexpr std::string_view kHealthExpiredHint = "设置了到期日期并且已经过了。";
inline constexpr std::string_view kHealthExpiring = "30 天内到期";
inline constexpr std::string_view kHealthExpiringHint =
    "即将到期，请及时更新（仅提醒，不扣健康分）。";
inline constexpr std::string_view kHealthInsecure = "不安全的 HTTP 网址";
inline constexpr std::string_view kHealthInsecureHint =
    "公网网站使用明文 http://，建议核对是否支持 https://。";
std::string health_shared_by(int n);
std::string health_days_left(std::string_view info);
std::string health_all_good(int total, int score);
std::string health_summary(int total, int score, int weak, int reused, int old_cnt, int expired,
                           int insecure);
std::string health_without_totp(int n);

// ---- backups / import / export / change master / vault settings -----------------
inline constexpr std::string_view kBackupsTitle = "备份与恢复";
inline constexpr std::string_view kBackupsIntro =
    "每次保存、删除、导入、恢复或改主密码之前，程序都会自动拍一张加密快照（保留最近 20 "
    "张，加上每天、每周各一张）。快照用拍摄当时的主密码加密。";
inline constexpr std::string_view kBackupsRestoreNote =
    "恢复之前程序会先给当前库拍一张快照，所以恢复本身也可以撤销（在列表里选“恢复前”的那一张再恢复一"
    "次）。";
inline constexpr std::string_view kBackupsNone = "还没有备份。";
inline constexpr std::string_view kBackupChoose = "请先选择一条备份记录。";
inline constexpr std::string_view kBtnBackupNow = "立即备份";
inline constexpr std::string_view kBtnBackupVerify = "验证";
inline constexpr std::string_view kBtnBackupPreview = "预览差异";
inline constexpr std::string_view kColTime = "时间";
inline constexpr std::string_view kColReason = "原因";
inline constexpr std::string_view kColSize = "大小";
inline constexpr std::string_view kBackupCreated = "已创建备份";
inline constexpr std::string_view kBackupPreviewPrompt =
    "预览会用当前的主密码打开这份备份。如果它是用别的主密码做的（比如改主密码之前），请在下面填那个"
    "密码；留空就是用当前的。";
inline constexpr std::string_view kBackupOtherPassword = "这份备份的主密码（留空 = 当前主密码）";
inline constexpr std::string_view kRestoreNothingSelected = "请至少勾选一个条目。";
inline constexpr std::string_view kBackupVerifyTitle = "验证备份";
inline constexpr std::string_view kBackupVerifyPrompt =
    "验证需要这份备份拍摄时用的主密码。没改过主密码的话就是现在的主密码；改过的话请填旧的。";
std::string backup_verified(int entries, int groups, int trash, std::string_view time);
inline constexpr std::string_view kReasonSave = "保存之前";
inline constexpr std::string_view kReasonDelete = "删除之前";
inline constexpr std::string_view kReasonImport = "导入之前";
inline constexpr std::string_view kReasonRestore = "恢复之前";
inline constexpr std::string_view kReasonRekey = "更改主密码之前";
inline constexpr std::string_view kReasonMerge = "合并之前";
inline constexpr std::string_view kReasonCreate = "创建库时";
inline constexpr std::string_view kReasonUpgrade = "升级格式之前";
inline constexpr std::string_view kReasonManual = "手动备份";
inline constexpr std::string_view kReasonPrevious = "上一代文件";
inline constexpr std::string_view kReasonExport = "导出时";
inline constexpr std::string_view kRestorePreviewTitle = "恢复预览";
inline constexpr std::string_view kRestoreChooseMode = "恢复方式";
inline constexpr std::string_view kRestoreModeEntries = "只恢复选中的条目";
inline constexpr std::string_view kRestoreModeMerge = "合并进当前库";
inline constexpr std::string_view kRestoreModeReplace = "整库替换";
inline constexpr std::string_view kRestoreEntriesHint =
    "把勾选的条目恢复成备份里的样子；当前版本进入历史，已经不存在的会重新建出来。";
inline constexpr std::string_view kRestoreMergeHint =
    "按合并规则把备份并入当前库：谁改得新就用谁，另一份进历史，不会删除现有条目。";
inline constexpr std::string_view kRestoreReplaceHint =
    "整个库换成备份的内容。只在当前库里的条目会消失（它们仍在恢复前的快照里）。";
inline constexpr std::string_view kRestoreReplaceWord = "替换";
inline constexpr std::string_view kRestoreReplaceConfirm =
    "整库替换会让当前库变成备份的内容。\n请输入“替换”确认：";
inline constexpr std::string_view kBtnRestore = "恢复";
inline constexpr std::string_view kDiffOnlyInBackup = "只在备份里（可以找回）";
inline constexpr std::string_view kDiffOnlyInBackupHint = "当前库里没有这些条目。";
inline constexpr std::string_view kDiffChanged = "内容不同";
inline constexpr std::string_view kDiffChangedHint =
    "两边都有，但内容不一样；这里显示的是备份里的版本。";
inline constexpr std::string_view kDiffOnlyInCurrent = "只在当前库里";
inline constexpr std::string_view kDiffOnlyInCurrentHint =
    "整库替换时这些条目会消失；其他方式不会动它们。";
std::string diff_summary(int only_backup, int changed, int only_current, int same);
inline constexpr std::string_view kDiffNothing = "这份备份和当前库没有差别。";
inline constexpr std::string_view kRestoreDone = "恢复完成";
std::string stats_line(int added, int updated, int removed, int moved, int groups_added,
                       int groups_removed);

inline constexpr std::string_view kImportTitle = "导入";
inline constexpr std::string_view kImportKdbx = "KDBX 文件（KeePassXC / KeePass）";
inline constexpr std::string_view kImportCsv =
    "CSV 文件（浏览器、Bitwarden、1Password、LastPass…）";
inline constexpr std::string_view kImportFileLabel = "选择文件";
inline constexpr std::string_view kImportKdbxPassword = "这个文件的主密码";
inline constexpr std::string_view kImportChooseFile = "选择文件…";
inline constexpr std::string_view kImportNoFile = "还没有选择文件";
inline constexpr std::string_view kImportCsvNote = "CSV 是明文文件。导入完成后建议把它安全删除。";
inline constexpr std::string_view kBtnImportNow = "导入";
std::string imported_csv(int added, int skipped);
inline constexpr std::string_view kImportedKdbx = "导入完成";

inline constexpr std::string_view kExportTitle = "导出";
inline constexpr std::string_view kExportKdbx = "加密的 KDBX 文件（推荐）";
inline constexpr std::string_view kExportCsv = "CSV 文件（明文，不安全）";
inline constexpr std::string_view kExportNeedMaster = "请输入当前的主密码。";
inline constexpr std::string_view kExportMasterPrompt = "当前主密码（再次确认）";
inline constexpr std::string_view kExportFilePassword = "导出文件的新密码";
inline constexpr std::string_view kExportFilePasswordNote =
    "导出文件用这个密码加密，建议和主密码不同。需要时可再选一个密钥文件。";
inline constexpr std::string_view kExportCsvWarningTitle = "警告：CSV 导出是明文";
inline constexpr std::string_view kExportCsvWarning =
    "CSV 文件里的所有密码、API 密钥和笔记都是没有加密的明文。\n"
    "任何能拿到这个文件的人（包括云盘、备份软件、恶意程序）都能直接看到全部内容。\n"
    "只在必须迁移到别的软件时使用，导出后请立刻导入并安全删除这个文件。";
inline constexpr std::string_view kExportCsvAreYouSure = "真的要导出没有加密的 CSV 文件吗？";
inline constexpr std::string_view kExportCsvConfirmWord = "明文";
inline constexpr std::string_view kExportCsvConfirmPrompt =
    "我明白文件是明文的。请输入“明文”确认：";
inline constexpr std::string_view kExportCsvNotConfirmed = "请输入确认字样。";
inline constexpr std::string_view kBtnExportNow = "导出…";
inline constexpr std::string_view kExportDone = "导出完成";
std::string export_done_at(std::string_view path);

inline constexpr std::string_view kChangeMasterTitle = "更改主密码";
inline constexpr std::string_view kChangeCurrent = "当前主密码";
inline constexpr std::string_view kChangeNew = "新的主密码";
inline constexpr std::string_view kChangeNeedCurrent = "请输入当前的主密码。";
inline constexpr std::string_view kChangePurgeBackups =
    "同时删除所有历史备份快照（不可撤销，仅在怀疑旧密码已泄露时勾选）";
inline constexpr std::string_view kChangeNote =
    "整个库会用新的主密码重新加密。注意：已有的旧备份仍然需要旧的主密码才能打开，请把旧密码保留到你"
    "确认不再需要旧备份为止。";
inline constexpr std::string_view kChangeDone = "主密码已更改";
inline constexpr std::string_view kBtnChange = "更改";

inline constexpr std::string_view kVaultSettingsTitle = "密码库设置";
inline constexpr std::string_view kVaultAutolockLabel = "无操作多少秒后自动锁定（0 = 永不）";
std::string vault_autolock_invalid(int min_v, int max_v);
inline constexpr std::string_view kVaultClipClearLabel =
    "复制的机密多少秒后清除剪贴板（0 = 不清除）";
std::string vault_clip_clear_invalid(int min_v, int max_v);
inline constexpr std::string_view kVaultPreventCapture = "防止截屏和录屏（密码库页面显示期间）";
inline constexpr std::string_view kVaultPreventCaptureNote =
    "使用 Windows 的“排除捕获”功能；在较旧的系统上可能显示为黑块或不生效。";
inline constexpr std::string_view kVaultSettingsSaved = "已保存";
std::string vault_kdf_info(std::string_view kdf);

// ---- settings / updates / diagnostics / startup / errors ------------------------
inline constexpr std::string_view kSettingsTitle = "设置";
inline constexpr std::string_view kSettingsAutoSaved = "所有设置改动会自动保存。";
inline constexpr std::string_view kSettingsAppearanceTitle = "外观";
inline constexpr std::string_view kSettingsTheme = "颜色模式";
inline constexpr std::string_view kSettingsThemeHint =
    "切换深浅色时，系统标题栏与原生控件需重启后生效。";
inline constexpr std::string_view kThemeSystem = "跟随系统";
inline constexpr std::string_view kThemeLight = "浅色";
inline constexpr std::string_view kThemeDark = "深色";
inline constexpr std::string_view kSettingsAccent = "强调色";
inline constexpr std::string_view kSettingsRestartPrompt = "原生深浅色模式将在重启后完整生效。";
inline constexpr std::string_view kBtnRestartNow = "立即重启";
inline constexpr std::string_view kSettingsGeneralTitle = "通用";
inline constexpr std::string_view kSettingsAutoStart = "开机自启（最小化到托盘）";
inline constexpr std::string_view kSettingsNotifications = "显示通知";
inline constexpr std::string_view kSettingsNotificationsHint =
    "关闭后不再弹出更新和 SSH 密钥使用的提示。";
inline constexpr std::string_view kSettingsUpdateTitle = "更新";
inline constexpr std::string_view kSettingsAboutTitle = "关于";
inline constexpr std::string_view kAboutVersionLabel = "版本";
inline constexpr std::string_view kAboutDeviceLabel = "设备名称";

inline constexpr std::string_view kUpdateAuto = "自动下载更新";
inline constexpr std::string_view kUpdateAutoHint = "发现经过签名校验的新版本后自动在后台下载。";
inline constexpr std::string_view kUpdateChecking = "正在检查更新…";
inline constexpr std::string_view kUpdateBannerTitle = "有新版本";
std::string update_banner_available(std::string_view v);
std::string update_banner_ready(std::string_view v);
inline constexpr std::string_view kUpdateMandatorySuffix = "（必须更新）";
inline constexpr std::string_view kUpdatePrepareFailedTitle = "无法安装更新";
std::string update_prepare_failed(std::string_view reason);
std::string update_apply_failed(std::string_view reason);
inline constexpr std::string_view kUpdateApplyFailedTitle = "MoonPassword 更新";
inline constexpr std::string_view kUpdateButtonCheck = "检查更新";
inline constexpr std::string_view kUpdateButtonDownload = "下载";
inline constexpr std::string_view kUpdateButtonInstall = "重启并更新";
inline constexpr std::string_view kUpdateDevBuild = "开发版本：自动更新已关闭";
inline constexpr std::string_view kUpdateNotConfigured = "尚未配置更新地址";
std::string update_up_to_date(std::string_view v);
std::string update_available(std::string_view v, bool required);
std::string update_downloading(std::string_view v, std::string_view pct);
std::string update_ready(std::string_view v, bool required);
std::string update_error(std::string_view reason);
std::string update_current(std::string_view v);

inline constexpr std::string_view kDiagIntro =
    "运行状态、核心版本与排障报告（绝不包含任何密码或私钥）。";
inline constexpr std::string_view kDiagCoreLabel = "Go 核心";
inline constexpr std::string_view kDiagVaultLabel = "密码库";
inline constexpr std::string_view kDiagCoreRunning = "运行中";
inline constexpr std::string_view kDiagCoreStopped = "未运行";
inline constexpr std::string_view kDiagVaultUnlocked = "已解锁";
inline constexpr std::string_view kDiagVaultLocked = "已锁定";
inline constexpr std::string_view kDiagReportTitle = "诊断报告";
inline constexpr std::string_view kDiagReportHint = "可直接复制发送给排障人员。";
inline constexpr std::string_view kDiagCopy = "复制诊断信息";
inline constexpr std::string_view kDiagCopied = "诊断信息已复制";
inline constexpr std::string_view kDiagOpenLogs = "打开日志文件夹";
inline constexpr std::string_view kDiagOpenData = "打开数据文件夹";
inline constexpr std::string_view kDiagUnavailable = "暂时无法读取诊断信息";

inline constexpr std::string_view kStartupFailedTitle = "MoonPassword 无法启动";
inline constexpr std::string_view kKeyCorruptTitle = "数据库密钥文件已损坏";
std::string key_corrupt_text(std::string_view detail);
inline constexpr std::string_view kCoreMissingText =
    "找不到核心库 moonpassword_core.dll，请重新安装或重新解压完整的安装包。";
inline constexpr std::string_view kKeyMigrationWarning =
    "数据库密钥尚未迁移到 DPAPI，已暂时继续使用旧的密钥文件。";

// ---- SSH strings ----------------------------------------------------------------
inline constexpr std::string_view kValidationMasterRequired = "请输入主密码。";
inline constexpr std::string_view kSshAgentNotRunning =
    "SSH 代理还没开启，这把钥匙暂时不会提供给 ssh。";
inline constexpr std::string_view kSshBtnEnableAgent = "开启 SSH 代理";
inline constexpr std::string_view kSshProblemPassphrase =
    "密钥本身还加了口令，代理用不了。点“去掉口令”输入一次即可。";
inline constexpr std::string_view kSshProblemExternal =
    "这个条目指向磁盘上的密钥文件（KeePassXC 的“外部文件”），MoonPassword 只用存在密码库里的密钥。";
inline constexpr std::string_view kSshProblemMissing = "条目里找不到密钥附件。";
inline constexpr std::string_view kSshProblemTooLarge = "密钥附件过大，不像是 SSH 私钥。";
inline constexpr std::string_view kSshProblemCorrupt = "密钥数据已损坏，无法读取。";
std::string ssh_unsupported(std::string_view reason);
inline constexpr std::string_view kErrSshNeedsPassphrase = "这把密钥有口令，请输入。";
inline constexpr std::string_view kErrSshWrongPassphrase = "口令不对。";
inline constexpr std::string_view kErrSshCorrupt = "密钥文件已损坏。";
inline constexpr std::string_view kErrSshTooExpensive =
    "这把密钥的加密参数大得异常，为安全起见没有尝试解密。";
inline constexpr std::string_view kErrSshDuplicate = "这把密钥已经在密码库里了。";
inline constexpr std::string_view kErrSshAgentUnavailable = "SSH 代理不可用。";
inline constexpr std::string_view kErrSshTooLarge = "文件太大，不像是 SSH 私钥。";

std::string ssh_used_title(const core::SshUse& u);
std::string ssh_used_text(const core::SshUse& u);
inline constexpr std::string_view kSshRefusedTitle = "已拒绝 SSH 签名请求";
std::string ssh_refused_text(const core::SshUse& u);
inline constexpr std::string_view kSshKeysNeededTitle = "SSH 需要解锁密码库";
std::string ssh_keys_needed_text(std::string_view program);

inline constexpr std::string_view kSshBlockFingerprint = "密码库里的密钥和这个文件对不上";
inline constexpr std::string_view kSshBlockPub =
    "旁边没有对得上的 .pub 文件，ssh 配置会找不到这把钥匙";
inline constexpr std::string_view kSshBlockAgent = "SSH 代理还没有列出这把钥匙";
std::string ssh_block_referenced(const std::vector<std::string>& files);
std::string ssh_used_by_hosts(const std::vector<std::string>& hosts);
std::string ssh_referenced_by(std::string_view file, int line);
inline constexpr std::string_view kSshPubMismatch = "旁边的 .pub 不是这把钥匙的公钥";

inline constexpr std::string_view kSshEnvNoOpenSshTitle = "没有找到 Windows 自带的 OpenSSH 客户端";
inline constexpr std::string_view kSshEnvNoOpenSshText =
    "在“设置 → 系统 → 可选功能”里添加“OpenSSH 客户端”。";
inline constexpr std::string_view kSshEnvServiceTitle =
    "Windows 的 OpenSSH Authentication Agent 服务占用了代理管道";
inline constexpr std::string_view kSshEnvServiceText =
    "停止并禁用这个服务（需要管理员权限），MoonPassword 才能接管 ssh "
    "的默认代理地址。也可以改用别的管道名，再在 ssh 配置里写 IdentityAgent。";
inline constexpr std::string_view kSshEnvPipeTakenTitle = "代理管道已被其它程序占用";
std::string ssh_env_pipe_taken_text(std::string_view pipe);
inline constexpr std::string_view kSshEnvGitTitle = "Git 用的是自带的 ssh，连不上这个代理";
inline constexpr std::string_view kSshEnvGitText =
    "Git for Windows 自带的 ssh 不认 Windows 命名管道。让 Git 改用 Windows 自带的 OpenSSH 后，git "
    "pull / push 就能用密码库里的密钥。";
inline constexpr std::string_view kSshEnvGitOtherTitle = "Git 指定了别的 ssh 程序";
std::string ssh_env_git_other_text(std::string_view cmd);
inline constexpr std::string_view kSshEnvAuthSockTitle = "SSH_AUTH_SOCK 指向了别的代理";
std::string ssh_env_auth_sock_text(std::string_view sock);

inline constexpr std::string_view kSshMenuImport = "导入 SSH 密钥…";
inline constexpr std::string_view kSshMenuGenerate = "生成 SSH 密钥…";
inline constexpr std::string_view kSshMenuMigrate = "查看 SSH 主机和迁移密钥…";
inline constexpr std::string_view kSshLabelType = "类型";
inline constexpr std::string_view kSshLabelFingerprint = "指纹";
inline constexpr std::string_view kSshLabelComment = "注释";
inline constexpr std::string_view kSshLabelPublicKey = "公钥";
inline constexpr std::string_view kSshLabelAgent = "提供给 SSH 代理";
inline constexpr std::string_view kSshAgentHint =
    "打开后，ssh、git 等程序能直接用这把钥匙登录，私钥不出密码库。";
inline constexpr std::string_view kSshBadgeLoaded = "已加载";
inline constexpr std::string_view kSshBadgeNotLoaded = "未加载";
inline constexpr std::string_view kSshBadgeAgentOff = "代理已关";
std::string ssh_badge_grace(std::int64_t until_unix);
std::string ssh_last_used(std::string_view when);
inline constexpr std::string_view kSshNeverUsed = "还没有被使用过";
inline constexpr std::string_view kSshBtnCopyPublic = "复制公钥";
inline constexpr std::string_view kSshBtnWritePub = "写入 .pub 文件…";
inline constexpr std::string_view kSshBtnExport = "导出私钥…";
inline constexpr std::string_view kSshBtnNormalize = "去掉口令…";
inline constexpr std::string_view kSshCopiedPublic = "公钥已复制";
std::string ssh_pub_written(std::string_view path);
inline constexpr std::string_view kSshPubSame = "那个 .pub 文件已经是这把钥匙的公钥。";
inline constexpr std::string_view kSshPubExists = "那里已有一个不同的 .pub 文件，没有覆盖。";
inline constexpr std::string_view kSshNormalizeTitle = "去掉密钥的口令";
inline constexpr std::string_view kSshNormalizeText =
    "密码库本身已加密。去掉密钥自己的口令后，SSH 代理就能直接使用它；导出时可以重新加口令。";
inline constexpr std::string_view kSshNormalizeDone = "已去掉口令";

inline constexpr std::string_view kSshHostsTitle = "限定主机";
inline constexpr std::string_view kSshHostsAny = "任何主机";
inline constexpr std::string_view kSshHostsHint =
    "只在 ssh 连接这些服务器时提供这把钥匙；钥匙多时可避免服务器因尝试次数过多而拒绝登录。";
inline constexpr std::string_view kSshHostsEdit = "设置…";
inline constexpr std::string_view kSshHostsPromptTitle = "限定这把钥匙用于哪些主机";
inline constexpr std::string_view kSshHostsPromptLabel = "手动添加规则";
inline constexpr std::string_view kSshHostsManualHint =
    "每行一个主机名（可用 * 和 ?）、[主机]:端口或 SHA256 指纹。未选主机且规则为空时允许任何主机。";
inline constexpr std::string_view kSshHostsConfigHeading = "SSH 配置里的主机";
inline constexpr std::string_view kSshHostsConfigLoading = "正在读取 SSH 配置…";
inline constexpr std::string_view kSshHostsConfigEmpty = "没有找到命名的 Host 条目。";
inline constexpr std::string_view kSshHostsConfigChoose = "选择配置文件…";
inline constexpr std::string_view kSshHostsConfigFilter = "搜索别名或地址";
inline constexpr std::string_view kSshHostsConfigUnknown =
    "无法从配置确定服务器标识，可手动填写主机密钥指纹。";
inline constexpr std::string_view kSshHostsConfigHint =
    "代理会用 known_hosts 中对应的服务器主机密钥识别所选主机。";
inline constexpr std::string_view kSshHostsInvalidAny =
    "有一行不是主机名、[主机]:端口或 SHA256 指纹，或者超过了 32 个。";
inline constexpr std::string_view kSshHostsSaved = "已更新限定主机";
std::string ssh_hosts_suggest(const std::vector<std::string>& hosts);
inline constexpr std::string_view kSshHostsUseSuggested = "只用于这些主机";
inline constexpr std::string_view kSshHostsUnboundNote =
    "没有限定时，任何服务器都可能被依次尝试这把钥匙。";

inline constexpr std::string_view kSshImportTitle = "导入 SSH 密钥";
inline constexpr std::string_view kSshImportIntro =
    "支持 OpenSSH、PEM（PKCS#1 / SEC1）、PKCS#8、DER 和 PuTTY .ppk（v2 / "
    "v3），加密的也可以。导入后私钥以 OpenSSH 格式保存在密码库里，可被 KeePassXC 直接使用。";
inline constexpr std::string_view kSshImportChooseFiles = "选择密钥文件…";
inline constexpr std::string_view kSshImportPasteLabel = "或者粘贴私钥文本";
inline constexpr std::string_view kSshImportPastePlaceholder =
    "-----BEGIN OPENSSH PRIVATE KEY-----";
inline constexpr std::string_view kSshImportPasteAdd = "检查粘贴的内容";
inline constexpr std::string_view kSshImportPasted = "粘贴的密钥";
inline constexpr std::string_view kSshImportEmpty = "还没有选择密钥。";
inline constexpr std::string_view kSshImportPassphrase = "口令";
inline constexpr std::string_view kSshImportUnlock = "解开";
inline constexpr std::string_view kSshImportReady = "可以导入";
inline constexpr std::string_view kSshImportNeedsPass = "需要口令";
inline constexpr std::string_view kSshImportWrongPass = "口令不对";
inline constexpr std::string_view kSshImportInVault = "已在密码库";
inline constexpr std::string_view kSshImportAgentToggle = "导入后提供给 SSH 代理";
std::string ssh_import_button(int n);
std::string ssh_imported_toast(int n);
std::string ssh_format_name(std::string_view format);

inline constexpr std::string_view kSshGenerateTitle = "生成 SSH 密钥";
inline constexpr std::string_view kSshGenerateIntro =
    "新钥匙只存在密码库里。把公钥贴到 GitHub、服务器的 authorized_keys 等处即可使用。";
inline constexpr std::string_view kSshGenerateType = "类型";
inline constexpr std::string_view kSshGenerateTitleLabel = "名称";
inline constexpr std::string_view kSshGenerateTitlePlaceholder = "例如 GitHub、公司跳板机";
inline constexpr std::string_view kSshGenerateComment = "注释（写进公钥末尾）";
inline constexpr std::string_view kSshGenerateButton = "生成";
inline constexpr std::string_view kSshGenerateDone = "已生成。复制下面的公钥，贴到要登录的地方。";
inline constexpr std::string_view kSshTypeEd25519Hint = "推荐：短小、快、安全";
inline constexpr std::string_view kSshTypeRsaHint = "兼容很老的服务器";
inline constexpr std::string_view kSshTypeEcdsaHint = "少数设备只认 ECDSA";

inline constexpr std::string_view kSshExportTitle = "导出私钥";
inline constexpr std::string_view kSshExportWarning =
    "导出的文件就是私钥本身，拿到它的人能以你的身份登录。只在确实需要时导出，用完删除。";
inline constexpr std::string_view kSshExportFormat = "格式";
inline constexpr std::string_view kSshExportPassphrase = "给文件加口令（可留空）";
inline constexpr std::string_view kSshExportMaster = "主密码";
inline constexpr std::string_view kSshExportButton = "导出…";
std::string ssh_exported(std::string_view path);
inline constexpr std::string_view kSshFormatOpenSsh = "OpenSSH（推荐）";
inline constexpr std::string_view kSshFormatPkcs8 = "PKCS#8";
inline constexpr std::string_view kSshFormatPem = "PEM（RSA / ECDSA）";

inline constexpr std::string_view kSshMigrateTitle = "把 ~/.ssh 的密钥移进密码库";
inline constexpr std::string_view kSshMigrateIntro =
    "导入后 ssh 通过 MoonPassword "
    "的代理使用这些钥匙。私钥文件默认保留；只有确认一切正常、且没有别的程序直接读取它时，才可以选择"
    "移到回收站。";
inline constexpr std::string_view kSshMigrateScanning = "正在读取 SSH 配置并查找私钥…";
std::string ssh_config_title(int count);
inline constexpr std::string_view kSshConfigEmpty = "没有找到明确命名的 Host 条目。";
inline constexpr std::string_view kSshConfigPartial = "部分 SSH 配置无法读取或超出扫描范围。";
inline constexpr std::string_view kSshConfigAgentHint =
    "下方显示配置文件中声明的值。把对应私钥导入密码库并启用代理后，可继续用 ssh "
    "主机别名连接。OpenSSH 会按原配置选择密钥和代理。";
std::string ssh_migrate_found(int n, std::string_view dir);
inline constexpr std::string_view kSshMigrateNeedAgent = "SSH 代理还没开。迁移会顺便打开它。";
inline constexpr std::string_view kSshMigrateImport = "导入选中的密钥";
std::string ssh_migrate_done(int imported, int skipped);
inline constexpr std::string_view kSshMigrateRecycle = "把可以安全删除的私钥文件移到回收站";
inline constexpr std::string_view kSshMigrateRecycleHint =
    "只列出通过全部检查的文件；回收站里还能还原。";
std::string ssh_migrate_recycled(int n);
inline constexpr std::string_view kSshMigrateKeep = "保留";
inline constexpr std::string_view kSshMigrateNothingToRecycle =
    "没有可以安全移走的文件，私钥文件都保留在原处。";
inline constexpr std::string_view kSshMigrateImportedState = "已导入";
inline constexpr std::string_view kSshMigrateSkippedState = "跳过";
inline constexpr std::string_view kSshMigrateFailedState = "失败";

inline constexpr std::string_view kSshSettingsTitle = "SSH 代理";
inline constexpr std::string_view kSshSettingsDesc =
    "让 ssh、git、VS Code 直接使用密码库里的 SSH 密钥，私钥不必放在 ~/.ssh。";
inline constexpr std::string_view kSshSettingEnable = "启用 SSH 代理";
inline constexpr std::string_view kSshSettingEnableHint =
    "监听 Windows ssh 的默认代理地址，不用改任何配置。";
inline constexpr std::string_view kSshSettingTtl = "密码库锁定后保留钥匙";
inline constexpr std::string_view kSshSettingTtlHint =
    "空闲自动锁定后，钥匙在代理里再留多久。手动锁定、锁屏、睡眠时立即清除。";
inline constexpr std::string_view kSshSettingForwarding = "允许经 ssh -A 转发使用";
inline constexpr std::string_view kSshSettingForwardingHint =
    "转发后，远端机器上的程序也能用你的钥匙签名。不需要就保持关闭。";
inline constexpr std::string_view kSshSettingNotify = "使用提醒";
inline constexpr std::string_view kSshNotifyFirst = "每个程序首次使用";
inline constexpr std::string_view kSshNotifyAll = "每次使用";
inline constexpr std::string_view kSshNotifyOff = "不提醒";
inline constexpr std::string_view kSshTtlFollow = "随密码库一起锁";
std::string ssh_ttl_hours(int h);
std::string ssh_ttl_minutes(int m);
inline constexpr std::string_view kSshStatusListening = "正在运行";
inline constexpr std::string_view kSshStatusStopped = "已关闭";
inline constexpr std::string_view kSshStatusConflict = "管道被占用";
inline constexpr std::string_view kSshStatusError = "启动失败";
inline constexpr std::string_view kSshStatusUnsupported = "此平台不支持";
std::string ssh_status_keys(int n, bool grace, std::int64_t until_unix);
inline constexpr std::string_view kSshBtnSelfTest = "自检";
std::string ssh_self_test_ok(int n);
std::string ssh_self_test_failed(std::string_view error);
inline constexpr std::string_view kSshBtnFixGit = "让 Git 使用 Windows OpenSSH";
inline constexpr std::string_view kSshFixGitTitle = "修改 Git 的全局配置？";
std::string ssh_fix_git_text(std::string_view command);
inline constexpr std::string_view kSshBtnUndoGit = "撤销 Git 设置";
inline constexpr std::string_view kSshGitFixed = "Git 现在使用 Windows OpenSSH";
inline constexpr std::string_view kSshGitUndone = "已撤销 Git 的 ssh 设置";
std::string ssh_git_failed(std::string_view error);
inline constexpr std::string_view kSshRecentTitle = "最近使用";
inline constexpr std::string_view kSshRecentEmpty = "还没有程序使用过 SSH 钥匙。";
inline constexpr std::string_view kSshServiceFixButton = "停止并禁用该服务…";
inline constexpr std::string_view kSshServiceFixTitle = "停止 Windows 的 SSH 代理服务？";
inline constexpr std::string_view kSshServiceFixText =
    "将以管理员身份运行：\nsc.exe stop ssh-agent\nsc.exe config ssh-agent start= "
    "disabled\n\nWindows 会弹出权限确认。";
inline constexpr std::string_view kSshServiceFixed = "服务已停止，正在重新启动 MoonPassword 的代理";

} // namespace moonpassword::logic::strings
