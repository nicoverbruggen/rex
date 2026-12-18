# Build on Linux with Clang and LLD. Generate import libraries from the
# Windows APIs we use so the build needs no Windows SDK or Steam SDK.
BUILD ?= build
WINE ?= wine
CFLAGS := --target=x86_64-pc-windows-msvc -std=c17 -O2 -Wall -Wextra -Werror -ffreestanding
KERNEL32 := CreateFileW ReadFile CloseHandle GetFileSizeEx GetModuleFileNameW
ADVAPI32 := CryptAcquireContextW CryptCreateHash CryptHashData CryptGetHashParam CryptDestroyHash CryptReleaseContext
LIBS := $(BUILD)/kernel32.lib $(BUILD)/advapi32.lib

$(BUILD)/steam_api64.dll: adapter.c $(LIBS)
	clang $(CFLAGS) -c $< -o $(BUILD)/adapter.obj
	lld-link /dll /noentry /nodefaultlib /Brepro /out:$@ $(BUILD)/adapter.obj $(LIBS)

$(BUILD)/kernel32.lib: API = $(KERNEL32)
$(BUILD)/advapi32.lib: API = $(ADVAPI32)
$(BUILD)/%.lib: Makefile
	mkdir -p $(BUILD)
	printf '%s\n' 'LIBRARY $*.dll' EXPORTS $(API) > $(BUILD)/$*.def
	lld-link /lib /machine:x64 /def:$(BUILD)/$*.def /out:$@

$(BUILD)/test.exe: test.c adapter.c $(LIBS)
	clang $(CFLAGS) -c $< -o $(BUILD)/test.obj
	lld-link /entry:test /subsystem:console /nodefaultlib /Brepro /out:$@ $(BUILD)/test.obj $(LIBS)

.PHONY: test
test: $(BUILD)/test.exe $(BUILD)/steam_api64.dll
	@test -n "$(GAME)" || { echo "Set GAME to the GOG folder containing REX.exe or M2EX.exe"; exit 1; }
	cmp "$(BUILD)/steam_api64.dll" "$(GAME)/steam_api64.dll"
	cd "$(GAME)" && "$(WINE)" "$(abspath $<)"
