# MoonPassword build entry points. Run from the repository root.
#
#   make test        Go unit tests (race detector on)
#   make vet         go vet + gofmt check
#   make dll         Windows x64 moonpassword_core.dll + header (needs mingw-w64)
#   make dll-smoke   build the Linux .so and run the C ABI smoke test
#   make dll-wine    run the Windows DLL under Wine (needs wine64)
#   make test-interop  C# interop tests against the Linux .so (needs a .NET SDK)
#   make build-windows-app  compile the Windows app (Avalonia + Lumen.UI) on Linux (EnableWindowsTargeting)
#   make apk         debug APK (needs JDK 17, Android SDK, make aar first)
#   make aar         Android AAR (needs gomobile + Android NDK, see below)
#   make dist-windows  update-ready zip of the Windows app (core/dist/moonpassword-windows.zip)
#   make dist-android  release APK signed with the key in ~/.config/moonpassword (or ~/.config/clipbridge)
#   scripts/release-local.sh   build + publish to the local release-publish service (see docs/update.md)
#   make clean

GO        ?= go
DOTNET    ?= $(shell command -v dotnet || echo $$HOME/.dotnet/dotnet)
MINGW_CC  ?= x86_64-w64-mingw32-gcc
# Ubuntu 22.04 ships `wine64`; 24.04 and later only `wine` (it runs 64-bit programs too).
WINE      ?= $(shell command -v wine64 || command -v wine || echo wine64)
DIST      := core/dist
JAVAPKG   ?= cloud.moonl.password.core
ANDROIDAPI ?= 26

# Android toolchain locations (override on other machines).
export ANDROID_HOME     ?= $(HOME)/Android/Sdk
export ANDROID_NDK_HOME ?= $(lastword $(sort $(wildcard $(ANDROID_HOME)/ndk/*)))
export JAVA_HOME        ?= /usr/lib/jvm/java-17-openjdk-amd64
export PATH := $(PATH):$(shell $(GO) env GOPATH)/bin

# Release identity (scripts/version.sh). The update service is the public release-publish at
# https://release.moonl.cloud (since 2026-11-20); the git-ignored release.local.env may override it.
-include release.local.env
CB_UPDATE_URL ?= https://release.moonl.cloud
CB_VERSION_VARS := $(shell scripts/version.sh)
export CB_VERSION_CODE := $(patsubst CB_VERSION_CODE=%,%,$(filter CB_VERSION_CODE=%,$(CB_VERSION_VARS)))
export CB_VERSION_NAME := $(patsubst CB_VERSION_NAME=%,%,$(filter CB_VERSION_NAME=%,$(CB_VERSION_VARS)))
export CB_UPDATE_URL

.PHONY: all test vet dll dll-smoke dll-wine test-interop build-windows-app aar apk dist-windows dist-android dist-macos check clean

all: test dll

test:
	cd core && $(GO) test -race ./...

vet:
	cd core && $(GO) vet ./...
	@out="$$(cd core && gofmt -l .)"; if [ -n "$$out" ]; then echo "gofmt needed:"; echo "$$out"; exit 1; fi

dll:
	mkdir -p $(DIST)/windows-amd64
	cd core && CGO_ENABLED=1 GOOS=windows GOARCH=amd64 CC=$(MINGW_CC) \
		$(GO) build -buildmode=c-shared -trimpath -ldflags="-s -w" \
		-o dist/windows-amd64/moonpassword_core.dll ./cmd/cbcore-dll
	cd core && CGO_ENABLED=0 GOOS=windows GOARCH=amd64 \
		$(GO) build -trimpath -ldflags="-s -w -H=windowsgui" \
		-o dist/windows-amd64/moonpassword-ssh-agent.exe ./cmd/moonpassword-ssh-agent

dll-smoke:
	mkdir -p $(DIST)/linux-amd64
	cd core && CGO_ENABLED=1 $(GO) build -buildmode=c-shared \
		-o dist/linux-amd64/libmoonpassword_core.so ./cmd/cbcore-dll
	gcc -Wall -Wextra -o $(DIST)/linux-amd64/smoke core/test/abi/smoke.c \
		-I$(DIST)/linux-amd64 -L$(DIST)/linux-amd64 -lmoonpassword_core \
		-Wl,-rpath,'$$ORIGIN'
	$(DIST)/linux-amd64/smoke

dll-wine: dll
	$(MINGW_CC) -Wall -Wextra -Wno-cast-function-type -o $(DIST)/windows-amd64/smoke_win.exe core/test/abi/smoke_win.c
	cd $(DIST)/windows-amd64 && WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" WINEPREFIX=$${WINEPREFIX:-$$HOME/.wine-moonpassword} \
		$(WINE) smoke_win.exe moonpassword_core.dll

test-interop: dll-smoke
	cmake --preset debug -S desktop -B desktop/out/build/debug
	cmake --build desktop/out/build/debug
	ctest --test-dir desktop/out/build/debug --output-on-failure

build-windows-app: dll
	cmake --preset release -S desktop -B desktop/out/build/release
	cmake --build desktop/out/build/release

# Prerequisites (not installed by this repo):
#   go install golang.org/x/mobile/cmd/gomobile@latest && gomobile init
#   ANDROID_HOME and ANDROID_NDK_HOME set
# Output is copied into the Android app's libs/ directory.
aar:
	@command -v gomobile >/dev/null || { echo "gomobile not found; see comment above"; exit 1; }
	mkdir -p android/app/libs
	cd core && gomobile bind -target=android/arm64,android/amd64 -androidapi $(ANDROIDAPI) \
		-javapkg $(JAVAPKG) -o ../android/app/libs/moonpassword-core.aar ./mobile

apk: aar
	cd android && ./gradlew --no-daemon :app:testDebugUnitTest :app:assembleDebug

# Windows release package: the C++23 + wxWidgets native binary plus moonpassword_core.dll,
# zipped flat so the updater can copy it over the install folder.
dist-windows: dll
	rm -rf $(DIST)/publish-win
	cmake --preset release -S desktop -B desktop/out/build/release \
		-DCB_VERSION_CODE=$(CB_VERSION_CODE) -DCB_VERSION_NAME=$(CB_VERSION_NAME) -DCB_UPDATE_URL=$(CB_UPDATE_URL)
	cmake --build desktop/out/build/release
	cmake --install desktop/out/build/release --prefix $(DIST)/publish-win
	cp $(DIST)/windows-amd64/moonpassword_core.dll $(DIST)/publish-win/moonpassword_core.dll
	cp $(DIST)/windows-amd64/moonpassword-ssh-agent.exe $(DIST)/publish-win/moonpassword-ssh-agent.exe
	python3 scripts/zipdir.py extensions/firefox $(DIST)/publish-win/MoonPassword-Firefox.zip manifest.json
	python3 scripts/zipdir.py $(DIST)/publish-win $(DIST)/moonpassword-windows.zip MoonPassword.exe moonpassword_core.dll moonpassword-ssh-agent.exe MoonPassword-Firefox.zip

# macOS package (Apple Silicon), built on Linux: zig links the Go core, rcodesign signs ad hoc
# (docs/plan-macos.md). Output: core/dist/moonpassword-macos.zip holding MoonPassword.app.
dist-macos:
	DOTNET=$(DOTNET) macos/build-app.sh

# Android release APK (versionCode/versionName/update URL stamped from the environment above).
dist-android: aar
	cd android && ./gradlew --no-daemon :app:assembleRelease
	@test -f android/app/build/outputs/apk/release/app-release.apk || { \
		echo "release APK is unsigned: create ~/.config/moonpassword/android-signing.properties (docs/update.md)"; exit 1; }

# Everything that can be verified on a Linux machine without a device.
check: vet test dll-smoke dll-wine aar apk

clean:
	rm -rf $(DIST) android/app/libs/*.aar
