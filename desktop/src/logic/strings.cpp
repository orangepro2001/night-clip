#include "moonpassword/logic/strings.hpp"

#include "moonpassword/core/core_events.hpp"
#include "moonpassword/logic/ssh_logic.hpp"
#include "moonpassword/logic/vault_logic.hpp"

namespace moonpassword::logic::strings {

std::string strength_bits(int bits) { return "约 " + std::to_string(bits) + " 位熵"; }

std::string key_file_chosen(std::string_view name) { return "密钥文件：" + std::string(name); }

std::string unlock_wait(int seconds) { return "请等待 " + std::to_string(seconds) + " 秒"; }

std::string vault_count(int n) { return std::to_string(n) + " 项"; }

std::string copied(std::string_view label, int clear_seconds) {
    if (clear_seconds > 0) {
        return "已复制" + std::string(label) + "，" + std::to_string(clear_seconds) +
               " 秒后自动清除剪贴板";
    }
    return "已复制" + std::string(label) + "（不会自动清除）";
}

std::string empty_trash_confirm(int n) {
    return "永久删除回收站里的 " + std::to_string(n) + " 个条目？这无法撤销。";
}

std::string trash_emptied(int n) { return "已永久删除 " + std::to_string(n) + " 个条目"; }

std::string val_too_large(std::string_view label) {
    return "“" + std::string(label) + "”太长（单项上限 256 KiB）。";
}

std::string val_field_name(std::string_view name) {
    return "自定义字段名“" + std::string(name) +
           "”无效：不能为空、不能超过 128 字节，也不能叫 Title / UserName / Password / URL / Notes "
           "/ otp。";
}

std::string val_field_duplicate(std::string_view name) {
    return "自定义字段“" + std::string(name) + "”重复了。";
}

std::string gen_length(int n) { return "长度：" + std::to_string(n); }
std::string gen_words(int n) { return "词数：" + std::to_string(n); }

std::string health_shared_by(int n) { return std::to_string(n) + " 个条目共用"; }

std::string health_days_left(std::string_view info) {
    if (info.empty()) {
        return "";
    }
    return "剩余 " + std::string(info) + " 天";
}

std::string health_all_good(int total, int score) {
    return "检查了 " + std::to_string(total) + " 个条目（健康分 " + std::to_string(score) +
           "/100），没有发现问题。";
}

std::string health_summary(int total, int score, int weak, int reused, int old_cnt, int expired,
                           int insecure) {
    return "健康分 " + std::to_string(score) + "/100（共 " + std::to_string(total) +
           " 个条目）：弱密码 " + std::to_string(weak) + "，重复 " + std::to_string(reused) +
           "，久未修改 " + std::to_string(old_cnt) + "，已过期 " + std::to_string(expired) +
           "，不安全 HTTP " + std::to_string(insecure) + "。双击或点“查看”跳到对应条目。";
}

std::string health_without_totp(int n) {
    return "另有 " + std::to_string(n) + " 个网站登录没有设置一次性验证码。";
}

std::string backup_verified(int entries, int groups, int trash, std::string_view time) {
    return "可以恢复：" + std::to_string(entries) + " 个条目，" + std::to_string(groups) +
           " 个分组，回收站 " + std::to_string(trash) + " 个，最近修改 " + std::string(time) + "。";
}

std::string diff_summary(int only_backup, int changed, int only_current, int same) {
    return "只在备份里 " + std::to_string(only_backup) + " 个，内容不同 " +
           std::to_string(changed) + " 个，只在当前库 " + std::to_string(only_current) +
           " 个，完全相同 " + std::to_string(same) + " 个。";
}

std::string stats_line(int added, int updated, int removed, int moved, int groups_added,
                       int groups_removed) {
    return "新增 " + std::to_string(added) + "，更新 " + std::to_string(updated) + "，删除 " +
           std::to_string(removed) + "，移动 " + std::to_string(moved) + "；分组新增 " +
           std::to_string(groups_added) + "，删除 " + std::to_string(groups_removed) + "。";
}

std::string imported_csv(int added, int skipped) {
    return "已导入 " + std::to_string(added) + " 个条目，跳过 " + std::to_string(skipped) + " 行。";
}

std::string export_done_at(std::string_view path) { return "已导出到 " + std::string(path); }

std::string vault_autolock_invalid(int min_v, int max_v) {
    return "自动锁定时间需要是 " + std::to_string(min_v) + " 到 " + std::to_string(max_v) +
           " 之间的整数（秒）；0 表示永不自动锁定。";
}

std::string vault_clip_clear_invalid(int min_v, int max_v) {
    return "清除时间需要是 0，或 " + std::to_string(min_v) + " 到 " + std::to_string(max_v) +
           " 之间的整数（秒）。";
}

std::string vault_kdf_info(std::string_view kdf) { return "当前加密：" + std::string(kdf); }

std::string update_banner_available(std::string_view v) {
    return "新版本 " + std::string(v) + " 可用。";
}

std::string update_banner_ready(std::string_view v) {
    return "新版本 " + std::string(v) + " 已下载，可以重启安装。";
}

std::string update_prepare_failed(std::string_view reason) {
    return "无法准备更新：\n\n" + std::string(reason);
}

std::string update_apply_failed(std::string_view reason) {
    return "MoonPassword 无法安装更新，已保留当前版本。\n\n" + std::string(reason);
}

std::string update_up_to_date(std::string_view v) {
    return "已是最新版本（" + std::string(v) + "）";
}

std::string update_available(std::string_view v, bool required) {
    return "发现新版本 " + std::string(v) + (required ? "（必须更新）" : "");
}

std::string update_downloading(std::string_view v, std::string_view pct) {
    return "正在下载 " + std::string(v) + "… " + std::string(pct);
}

std::string update_ready(std::string_view v, bool required) {
    return "版本 " + std::string(v) + " 已就绪，可以安装" + (required ? "（必须更新）" : "");
}

std::string update_error(std::string_view reason) { return "更新失败：" + std::string(reason); }

std::string update_current(std::string_view v) { return "当前版本 " + std::string(v); }

std::string key_corrupt_text(std::string_view detail) {
    return "为了不让已有的加密数据永久丢失，MoonPassword 不会自动重建密钥。\n"
           "请从备份恢复 devkey.dpapi，或在确认不需要旧数据后手动删除数据文件夹。\n\n" +
           std::string(detail);
}

std::string ssh_unsupported(std::string_view reason) {
    if (reason == "dsa")
        return "DSA 密钥已被 OpenSSH 10 移除，无法使用。请改用 Ed25519 密钥。";
    if (reason == "sk")
        return "这是硬件安全密钥（FIDO）的句柄，需要插着那把实体钥匙才能签名，MoonPassword "
               "不支持。";
    if (reason == "sshcom")
        return "这是 ssh.com 的私钥格式，请先用 ssh-keygen -i 转成 OpenSSH 格式。";
    if (reason == "putty1")
        return "这是很旧的 PuTTY 密钥格式，请先用新版 PuTTYgen 另存一次。";
    if (reason == "pbes1")
        return "这个 PKCS#8 文件用的是过时的加密方式，请用 openssl pkcs8 -topk8 -v2 aes-256-cbc "
               "重新加密。";
    if (reason == "public_only")
        return "这是公钥，不是私钥。登录需要的是同名不带 .pub 的那个文件。";
    if (reason == "certificate")
        return "这是证书，不是私钥。";
    if (reason == "rsa_small")
        return "RSA 密钥小于 2048 位，已不安全，请重新生成。";
    if (reason == "curve")
        return "这条椭圆曲线 SSH 不支持（只支持 P-256、P-384、P-521）。";
    if (reason == "multi")
        return "一个文件里有多把密钥，请分开保存后再导入。";
    if (reason == "cipher")
        return "用了无法识别的加密算法。";
    return "这不是可识别的 SSH 私钥文件。";
}

std::string ssh_used_title(const core::SshUse& u) {
    const auto prog = u.program_name();
    return !prog.empty() ? prog + " 用了 SSH 密钥" : "SSH 密钥被使用";
}

std::string ssh_used_text(const core::SshUse& u) {
    const std::string key =
        !u.title.empty() ? ("「" + u.title + "」") : ssh_text::short_fingerprint(u.fingerprint);
    std::string what = "签名";
    if (u.kind == "userauth") {
        if (!u.host.empty()) {
            what = "登录 " + (!u.user.empty() ? u.user + "@" : std::string{}) + u.host;
        } else {
            what = !u.user.empty() ? ("以 " + u.user + " 登录服务器") : "登录服务器";
        }
    } else if (u.kind == "sshsig") {
        what = (u.ns == "git") ? "签名 Git 提交" : ("签名（" + u.ns + "）");
    }
    return key + "：" + what + (u.forwarded ? "（经转发）" : "");
}

std::string ssh_refused_text(const core::SshUse& u) {
    if (u.reason == "forwarding")
        return "有请求经 ssh -A 转发过来；转发默认关闭，可在设置里打开。";
    if (u.reason == "no_keys")
        return "密码库已锁定，代理里没有可用的密钥。";
    if (u.reason == "unknown_key")
        return "请求的密钥已不在代理里。";
    if (u.reason == "host")
        return "这把钥匙限定了主机，请求来自别的服务器。";
    return "签名失败。";
}

std::string ssh_keys_needed_text(std::string_view program) {
    std::string prefix =
        !program.empty() ? (std::string(program) + " 想用 SSH 密钥，") : "有程序想用 SSH 密钥，";
    return prefix + "但密码库已锁定。点这里解锁后重试。";
}

std::string ssh_block_referenced(const std::vector<std::string>& files) {
    std::string joined;
    for (std::size_t i = 0; i < files.size(); ++i) {
        if (i > 0)
            joined += "、";
        joined += files[i];
    }
    return joined + " 直接读取这个文件（例如 SSHFS-Win、PuTTY），它们连不上代理";
}

std::string ssh_used_by_hosts(const std::vector<std::string>& hosts) {
    std::string joined = "ssh 配置里用于：";
    for (std::size_t i = 0; i < hosts.size(); ++i) {
        if (i > 0)
            joined += "、";
        joined += hosts[i];
    }
    return joined;
}

std::string ssh_referenced_by(std::string_view file, int line) {
    return std::string(file) + " 第 " + std::to_string(line) + " 行直接用到这个文件";
}

std::string ssh_env_pipe_taken_text(std::string_view pipe) {
    return std::string(pipe) +
           " 已有别的 SSH 代理（如 1Password、Bitwarden、KeePassXC）在用。关掉它的 SSH 代理，或给 "
           "MoonPassword 换一个管道名。";
}

std::string ssh_env_git_other_text(std::string_view cmd) {
    return "core.sshCommand 现在是 " + std::string(cmd) +
           "。如果它不是 Windows 自带的 OpenSSH，就用不了这个代理；MoonPassword "
           "不会改动你自己设置的值。";
}

std::string ssh_env_auth_sock_text(std::string_view sock) {
    return "环境变量 SSH_AUTH_SOCK = " + std::string(sock) +
           "，ssh 会去那里找钥匙而不是 MoonPassword。删掉这个变量，或把它设成 MoonPassword "
           "的管道名。";
}

std::string ssh_badge_grace(std::int64_t until_unix) {
    return "保留至 " + format_local_hhmm(until_unix);
}

std::string ssh_last_used(std::string_view when) { return "上次使用：" + std::string(when); }

std::string ssh_pub_written(std::string_view path) { return "已写入 " + std::string(path); }

std::string ssh_hosts_suggest(const std::vector<std::string>& hosts) {
    std::string out = "最近用于：";
    for (std::size_t i = 0; i < hosts.size(); ++i) {
        if (i > 0)
            out += "、";
        out += ssh_hosts::display(hosts[i]);
    }
    return out;
}

std::string ssh_import_button(int n) {
    return n > 0 ? ("导入 " + std::to_string(n) + " 把") : "导入";
}

std::string ssh_imported_toast(int n) { return "已导入 " + std::to_string(n) + " 把 SSH 密钥"; }

std::string ssh_format_name(std::string_view format) {
    if (format == "openssh" || format == "openssh-blob")
        return "OpenSSH";
    if (format == "pem-pkcs1")
        return "PEM（PKCS#1）";
    if (format == "pem-sec1")
        return "PEM（SEC1）";
    if (format == "pkcs8")
        return "PKCS#8";
    if (format == "pkcs8-enc")
        return "PKCS#8（加密）";
    if (format == "der-pkcs8")
        return "DER（PKCS#8）";
    if (format == "der-pkcs1")
        return "DER（PKCS#1）";
    if (format == "der-sec1")
        return "DER（SEC1）";
    if (format == "ppk2")
        return "PuTTY PPK v2";
    if (format == "ppk3")
        return "PuTTY PPK v3";
    return std::string(format);
}

std::string ssh_exported(std::string_view path) { return "已导出到 " + std::string(path); }

std::string ssh_config_title(int count) {
    return "SSH 主机配置（" + std::to_string(count) + " 条）";
}

std::string ssh_migrate_found(int n, std::string_view dir) {
    if (n == 0) {
        return std::string(dir) + " 里没有找到私钥。";
    }
    return "在 " + std::string(dir) + " 找到 " + std::to_string(n) + " 把私钥。";
}

std::string ssh_migrate_done(int imported, int skipped) {
    std::string s = "已导入 " + std::to_string(imported) + " 把";
    if (skipped > 0) {
        s += "，跳过 " + std::to_string(skipped) + " 把";
    }
    return s + "。";
}

std::string ssh_migrate_recycled(int n) {
    return "已把 " + std::to_string(n) + " 个私钥文件移到回收站";
}

std::string ssh_ttl_hours(int h) { return std::to_string(h) + " 小时"; }
std::string ssh_ttl_minutes(int m) { return std::to_string(m) + " 分钟"; }

std::string ssh_status_keys(int n, bool grace, std::int64_t until_unix) {
    if (n == 0) {
        return "没有加载钥匙（解锁密码库后加载）";
    }
    if (grace) {
        return "已加载 " + std::to_string(n) + " 把，保留至 " + format_local_hhmm(until_unix);
    }
    return "已加载 " + std::to_string(n) + " 把";
}

std::string ssh_self_test_ok(int n) {
    return "代理工作正常，列出了 " + std::to_string(n) + " 把钥匙。";
}

std::string ssh_self_test_failed(std::string_view error) {
    return "自检失败：" + std::string(error);
}

std::string ssh_fix_git_text(std::string_view command) {
    return "将执行：\n" + std::string(command) + "\n\n这只改 Git 用哪个 ssh 程序，可以随时撤销。";
}

std::string ssh_git_failed(std::string_view error) {
    return "修改 Git 配置失败：" + std::string(error);
}

} // namespace moonpassword::logic::strings
