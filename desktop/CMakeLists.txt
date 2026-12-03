cmake_minimum_required(VERSION 3.25)
project(MoonPassword LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(WIN32)
    enable_language(RC)
    if(NOT DEFINED CMAKE_RC_FLAGS OR CMAKE_RC_FLAGS STREQUAL "")
        set(CMAKE_RC_FLAGS "-c65001")
    endif()
endif()

find_package(nlohmann_json CONFIG REQUIRED)
find_package(miniz CONFIG REQUIRED)
find_package(Catch2 CONFIG REQUIRED)
find_package(wxWidgets CONFIG REQUIRED)

set(CB_VERSION_CODE "0" CACHE STRING "Build version code")
set(CB_VERSION_NAME "0.0.0-dev" CACHE STRING "Build version name")
set(CB_UPDATE_URL "" CACHE STRING "Build default update manifest URL")

add_compile_definitions(
    CB_VERSION_CODE=${CB_VERSION_CODE}
    CB_VERSION_NAME="${CB_VERSION_NAME}"
    CB_UPDATE_URL="${CB_UPDATE_URL}"
)

if(WIN32)
    add_compile_definitions(
        UNICODE
        _UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        __USE_MINGW_ANSI_STDIO=1
    )
endif()

set(MP_WARN_FLAGS
    -Wall
    -Wextra
    -Wpedantic
    -Wconversion
    -Wsign-conversion
    -Wno-unused-parameter
)

add_library(moonpassword_core_client STATIC
    src/core/core_abi.cpp
    src/core/core_client.cpp
    src/core/core_events.cpp
    src/core/core_api.cpp
    src/core/vault_api.cpp
    src/core/ssh_api.cpp
    src/core/account_sync_api.cpp
)
target_include_directories(moonpassword_core_client PUBLIC include)
target_link_libraries(moonpassword_core_client PUBLIC nlohmann_json::nlohmann_json)
target_compile_options(moonpassword_core_client PRIVATE ${MP_WARN_FLAGS})

add_library(moonpassword_logic STATIC
    src/logic/models.cpp
    src/logic/strings.cpp
    src/logic/error_messages.cpp
    src/logic/key_store.cpp
    src/logic/shell_prefs.cpp
    src/logic/app_launch.cpp
    src/logic/log_file.cpp
    src/logic/diagnostics_text.cpp
    src/logic/update_view.cpp
    src/logic/update_applier.cpp
    src/logic/ssh_logic.cpp
    src/logic/vault_logic.cpp
)
target_include_directories(moonpassword_logic PUBLIC include)
target_link_libraries(moonpassword_logic PUBLIC
    moonpassword_core_client
    nlohmann_json::nlohmann_json
    miniz::miniz
)
if(WIN32)
    target_link_libraries(moonpassword_logic PRIVATE advapi32)
endif()
target_compile_options(moonpassword_logic PRIVATE ${MP_WARN_FLAGS})

if(WIN32)
    add_library(moonpassword_platform STATIC
        src/platform/win32/dpapi_protector.cpp
        src/platform/win32/secure_clipboard.cpp
        src/platform/win32/single_instance.cpp
        src/platform/win32/session_watcher.cpp
        src/platform/win32/display_and_autostart.cpp
        src/platform/win32/system_and_ssh.cpp
    )
    target_link_libraries(moonpassword_platform PRIVATE crypt32 shell32 advapi32 user32 wtsapi32)
else()
    add_library(moonpassword_platform STATIC
        src/platform/stub/platform_stub.cpp
    )
endif()
target_include_directories(moonpassword_platform PUBLIC include)
target_link_libraries(moonpassword_platform PUBLIC moonpassword_logic)
target_compile_options(moonpassword_platform PRIVATE ${MP_WARN_FLAGS})

set(MP_GUI_SOURCES
    src/ui/main.cpp
    src/ui/theme.cpp
    src/ui/icons.cpp
    src/ui/widgets.cpp
    src/ui/tray_icon.cpp
    src/ui/app_controller.cpp
    src/ui/main_frame.cpp
    src/ui/diagnostics/diagnostics_page.cpp
    src/ui/ssh/ssh_dialogs.cpp
    src/ui/settings/account_settings_card.cpp
    src/ui/settings/vault_sync_settings_card.cpp
    src/ui/settings/ssh_settings_card.cpp
    src/ui/settings/settings_page.cpp
    src/ui/vault/vault_lock_panel.cpp
    src/ui/vault/entry_list_box.cpp
    src/ui/vault/entry_detail_pane.cpp
    src/ui/vault/vault_main_panel.cpp
    src/ui/vault/vault_page.cpp
    src/ui/vault/entry_editor_dialog.cpp
    src/ui/vault/vault_dialogs.cpp
    src/ui/vault/vault_backup_dialogs.cpp
)
if(WIN32)
    list(APPEND MP_GUI_SOURCES resources/moonpassword.rc)
endif()

add_executable(MoonPassword WIN32 ${MP_GUI_SOURCES})
if(WIN32)
    target_link_options(MoonPassword PRIVATE -Wl,--subsystem,windows)
endif()
target_include_directories(MoonPassword PRIVATE include src/ui)
target_link_libraries(MoonPassword PRIVATE
    moonpassword_logic
    moonpassword_platform
    wx::core
    wx::base
)
if(TARGET wx::adv)
    target_link_libraries(MoonPassword PRIVATE wx::adv)
endif()
target_compile_options(MoonPassword PRIVATE ${MP_WARN_FLAGS})

set(MP_CORE_DLL_DEFAULT "${CMAKE_CURRENT_SOURCE_DIR}/../core/dist/windows-amd64/moonpassword_core.dll")
if(WIN32 AND EXISTS "${MP_CORE_DLL_DEFAULT}")
    add_custom_command(TARGET MoonPassword POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${MP_CORE_DLL_DEFAULT}"
            "$<TARGET_FILE_DIR:MoonPassword>/moonpassword_core.dll"
    )
endif()
set(MP_SSH_HOST_DEFAULT "${CMAKE_CURRENT_SOURCE_DIR}/../core/dist/windows-amd64/moonpassword-ssh-agent.exe")
if(WIN32 AND EXISTS "${MP_SSH_HOST_DEFAULT}")
    add_custom_command(TARGET MoonPassword POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${MP_SSH_HOST_DEFAULT}"
            "$<TARGET_FILE_DIR:MoonPassword>/moonpassword-ssh-agent.exe"
    )
endif()

enable_testing()
add_executable(moonpassword_tests
    tests/logic_tests.cpp
    tests/core_interop_tests.cpp
)
target_include_directories(moonpassword_tests PRIVATE include)
target_link_libraries(moonpassword_tests PRIVATE
    moonpassword_core_client
    moonpassword_logic
    moonpassword_platform
    Catch2::Catch2WithMain
)
target_compile_definitions(moonpassword_tests PRIVATE
    MP_TEST_CORE_DLL_PATH="${MP_CORE_DLL_DEFAULT}"
)
target_compile_options(moonpassword_tests PRIVATE ${MP_WARN_FLAGS})

include(CTest)
include(Catch)
catch_discover_tests(moonpassword_tests)

install(TARGETS MoonPassword RUNTIME DESTINATION .)
