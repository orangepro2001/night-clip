#include "moonpassword/logic/error_messages.hpp"

#include "moonpassword/logic/strings.hpp"

namespace moonpassword::logic {

std::string error_for_code(std::string_view code) {
    if (code == "EXPIRED")
        return "已过期";
    if (code == "HASH_MISMATCH")
        return "校验失败";
    if (code == "TOO_LARGE")
        return "内容太大";
    if (code == "NO_SPACE")
        return "磁盘空间不足";
    if (code == "RATE_LIMITED")
        return "操作太频繁，请稍后再试";
    if (code == "INVALID")
        return "参数无效";
    if (code == "DB_UNAVAILABLE")
        return "本地数据库无法打开，数据可能已损坏或来自更新的版本";
    if (code == "KEY_INVALID")
        return "数据库密钥与现有数据不匹配，无法解锁本机数据";
    if (code == "NOT_INITIALIZED")
        return "核心尚未启动";
    if (code == "METHOD_NOT_FOUND")
        return "核心不支持这个操作（版本不匹配？）";
    if (code == "UPDATE_DISABLED")
        return "自动更新未启用";
    if (code == "UPDATE_FAILED")
        return "无法访问更新服务器，请稍后重试";
    if (code == "UPDATE_REJECTED")
        return "更新包的签名或格式不受信任，已拒绝";
    if (code == "INTERNAL")
        return "核心内部错误";
    if (code == "INIT_FAILED")
        return "核心初始化失败";
    if (code == "NOT_FOUND")
        return "找不到对应的内容";
    if (code == "DLL_LOAD_FAILED")
        return std::string(strings::kCoreMissingText);
    if (code.starts_with("VAULT_"))
        return error_for_vault(code);
    if (code.starts_with("SSH_"))
        return error_for_ssh(code);
    if (code.starts_with("SYNC_") || code.starts_with("PAIR_"))
        return error_for_sync(code);
    if (code.empty())
        return std::string(strings::kErrorTitle);
    return "发生未知错误（" + std::string(code) + "）";
}

std::string error_for_vault(std::string_view code, int retry_after_s) {
    if (code == "VAULT_LOCKED")
        return "密码库已锁定，请先解锁。";
    if (code == "VAULT_WRONG_CREDENTIALS")
        return "主密码或密钥文件不对，或文件已损坏。可以从备份恢复。";
    if (code == "VAULT_NOT_FOUND")
        return "找不到对应的条目、分组或备份。";
    if (code == "VAULT_EXISTS")
        return "密码库或目标文件已经存在（为了安全不会覆盖，请换一个文件名）。";
    if (code == "VAULT_UNSUPPORTED")
        return "这个库的加密参数不受支持或不安全。";
    if (code == "VAULT_NOT_EMPTY")
        return "这个分组里还有条目或子分组，请先删除或移走它们。";
    if (code == "VAULT_REVIEW")
        return "需要重新确认对方的文件，请刷新后再批准。";
    if (code == "VAULT_BROKEN")
        return "密码库状态异常。请先锁定，再重新解锁。";
    if (code == "RATE_LIMITED") {
        if (retry_after_s > 0) {
            return "错误次数过多，请 " + std::to_string(retry_after_s) + " 秒后再试。";
        }
        return "操作太频繁，请稍后再试";
    }
    if (code == "TOO_LARGE")
        return "内容太大，超过了允许的上限。";
    if (code == "INVALID")
        return "输入无效，请检查后重试。";
    return error_for_code(code);
}

std::string error_for_ssh(std::string_view code, std::string_view reason, bool wrong) {
    if (code == "SSH_KEY_UNSUPPORTED")
        return strings::ssh_unsupported(reason);
    if (code == "SSH_KEY_PASSPHRASE")
        return wrong ? std::string(strings::kErrSshWrongPassphrase)
                     : std::string(strings::kErrSshNeedsPassphrase);
    if (code == "SSH_KEY_CORRUPT")
        return std::string(strings::kErrSshCorrupt);
    if (code == "SSH_KEY_TOO_EXPENSIVE")
        return std::string(strings::kErrSshTooExpensive);
    if (code == "SSH_KEY_DUPLICATE")
        return std::string(strings::kErrSshDuplicate);
    if (code == "SSH_AGENT_UNAVAILABLE")
        return std::string(strings::kErrSshAgentUnavailable);
    if (code == "TOO_LARGE")
        return std::string(strings::kErrSshTooLarge);
    return error_for_vault(code);
}

std::string error_for_sync(std::string_view code) {
    if (code == "SYNC_SIGN_IN")
        return "请重新登录 Moon SSO。";
    if (code == "SYNC_ACCOUNT")
        return "此密码库已连接到另一 Moon SSO 账号。";
    if (code == "SYNC_EXISTS")
        return "该账号已有云端库，请使用 6 位码连接。";
    if (code == "SYNC_KEY")
        return "同步密钥无法解密云端密码库。";
    if (code == "SYNC_MISSING")
        return "没有找到此账号的云端密码库。";
    if (code == "SYNC_CONFLICT")
        return "其他设备刚更新了密码库，将自动重试。";
    if (code == "SYNC_DATA")
        return "云端密码库格式错误或超出大小限制。";
    if (code == "VAULT_LOCKED")
        return "解锁密码库后同步。";
    if (code == "PAIR_MISSING")
        return "没有等待中的配对。请先在新设备发起连接。";
    if (code == "PAIR_BUSY")
        return "近期已有配对请求，请等它的有效期结束后再试。";
    if (code == "PAIR_INVALID" || code == "PAIR_STATE")
        return "配对已失效，请重新发起。";
    if (code == "PAIR_CONFIRM")
        return "核对当前两台设备的 6 位码后再批准。";
    return "同步暂时失败，连接后将自动重试。";
}

} // namespace moonpassword::logic
