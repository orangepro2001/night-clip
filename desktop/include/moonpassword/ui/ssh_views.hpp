#pragma once

#include <string_view>

#include <wx/window.h>

#include "moonpassword/logic/models.hpp"
#include "moonpassword/ui/app_controller.hpp"

namespace moonpassword::ui {

/// Edit host restrictions on an SSH key entry (`ssh.set_hosts`). Returns true if updated.
bool show_ssh_hosts_dialog(wxWindow* parent, AppController& controller,
                           const logic::SshKeyInfo& key);

/// Import one or more SSH private keys from file or pasted text (`ssh.inspect` / `ssh.import`).
bool show_ssh_import_dialog(wxWindow* parent, AppController& controller,
                            std::string_view default_group_id = {});

/// Generate a new SSH key stored inside the vault (`ssh.generate`). Returns true if created.
bool show_ssh_generate_dialog(wxWindow* parent, AppController& controller,
                              std::string_view default_group_id = {});

/// Export an SSH private key out of the vault (`ssh.export`).
bool show_ssh_export_dialog(wxWindow* parent, AppController& controller,
                            const logic::SshKeyInfo& key);

/// Scan `~/.ssh` for keys & SSH config hosts, batch-import, and safely recycle originals.
bool show_ssh_migrate_dialog(wxWindow* parent, AppController& controller);

} // namespace moonpassword::ui
