// Offline adapter for the English GOG versions of Rome Gold and Medieval II.
// Only the x64 interfaces used by the 04/12 build are supported.
#include <stdint.h>
#include <stddef.h>

typedef uint32_t DWORD;
typedef uintptr_t Handle;
#define IMPORT __declspec(dllimport)
#define EXPORT __declspec(dllexport)
IMPORT Handle CreateFileW(const wchar_t *, DWORD, DWORD, void *, DWORD, DWORD, Handle);
IMPORT int ReadFile(Handle, void *, DWORD, DWORD *, void *);
IMPORT int CloseHandle(Handle);
IMPORT int GetFileSizeEx(Handle, int64_t *);
IMPORT DWORD GetModuleFileNameW(Handle, wchar_t *, DWORD);
IMPORT int CryptAcquireContextW(Handle *, const wchar_t *, const wchar_t *, DWORD, DWORD);
IMPORT int CryptCreateHash(Handle, DWORD, Handle, DWORD, Handle *);
IMPORT int CryptHashData(Handle, const void *, DWORD, DWORD);
IMPORT int CryptGetHashParam(Handle, DWORD, void *, DWORD *, DWORD);
IMPORT int CryptDestroyHash(Handle);
IMPORT int CryptReleaseContext(Handle, DWORD);

static Handle open_read(const wchar_t *path) {
    return CreateFileW(path, 0x80000000, 7, NULL, 3, 0, 0);
}

static int installed(const wchar_t *path) {
    Handle file = open_read(path);
    if (file == UINTPTR_MAX) return 0;
    int64_t size;
    int ok = GetFileSizeEx(file, &size) && size > 0;
    CloseHandle(file);
    return ok;
}

static int matches(Handle provider, const wchar_t *path, const char *sha256) {
    static const char hex[] = "0123456789abcdef";
    static unsigned char buffer[65536];
    unsigned char digest[32];
    DWORD length = sizeof digest, count;
    Handle hash;
    Handle file = open_read(path);
    if (file == UINTPTR_MAX) return 0;

    int ok = 0;
    if (CryptCreateHash(provider, 0x800c /* CALG_SHA_256 */, 0, 0, &hash)) {
        while (ReadFile(file, buffer, sizeof buffer, &count, NULL)) {
            if (!count) {
                ok = CryptGetHashParam(hash, 2 /* HP_HASHVAL */, digest, &length, 0)
                    && length == sizeof digest;
                break;
            }
            if (!CryptHashData(hash, buffer, count, 0)) break;
        }
        CryptDestroyHash(hash);
    }
    CloseHandle(file);
    for (DWORD i = 0; ok && i < length; ++i) {
        ok = sha256[2*i] == hex[digest[i] >> 4] && sha256[2*i+1] == hex[digest[i] & 15];
    }
    return ok;
}

typedef enum { NO_GAME, ROME, MEDIEVAL } Game;

// A file match identifies a supported build. It cannot verify a purchase.
static Game check_files(const wchar_t *exe) {
    Handle provider;
    if (!CryptAcquireContextW(&provider, NULL, NULL, 24 /* PROV_RSA_AES */, 0xf0000000))
        return NO_GAME;
    Game game = NO_GAME;
    // Rome Gold, build 59209560815652407, includes Barbarian Invasion.
    if (matches(provider, L"goggame-2036471751.info", "d458944c20f42a4afac2428ae964ffb478e8b67bafaeca7c64042d965b401d50")
        && matches(provider, exe, "4f476dd5296134fc5a8e2eca73ad110922051740611236dfb523a3a24becfaa2")
        && matches(provider, L"RomeTW.exe", "c6641dc091c7a7073b27d83076970b826ee2b45937a38684e9802327b75bbc7b")
        && matches(provider, L"RomeTW-BI.exe", "932d31c647d22ab5ee720730e40ba7e91cc39b2aaf43d2a13289f9d5b1705124")
        && installed(L"data\\packs\\game_init.pak") && installed(L"data\\packs\\ui_0.pak")
        && installed(L"bi\\data\\world\\maps\\campaign\\barbarian_invasion\\descr_strat.txt")) {
        game = ROME;
    }
    // Medieval II, build 59215530343610336.
    if (game == NO_GAME
        && matches(provider, L"goggame-1602633329.info", "4d62cd75c7932379c576f0ef5253eabd377c3f3ee9060dbb9904809b35f69708")
        && matches(provider, exe, "21c5c38ae7933d3fd3de9bdfeaaf7af7904ab3724ce12d8d35eac8f245f79da3")
        && matches(provider, L"medieval2.exe", "ac75b431803ccfb1a63a9936603e5503b61f1fd7b4bc7dc1bf2991c73fd6c3ab")
        && installed(L"packs\\data_0.pack") && installed(L"packs\\localized.pack")) {
        game = MEDIEVAL;
    }
    CryptReleaseContext(provider, 0);
    return game;
}

static Game check_installation(void) {
    wchar_t exe[1024];
    DWORD length = GetModuleFileNameW(0, exe, 1024);
    if (!length || length >= 1024) return NO_GAME;
    return check_files(exe);
}

static Game active_game;
static void init_tables(void);

EXPORT int SteamInternal_SteamAPI_Init(const char *versions, char *error) {
    (void)versions;
    (void)error;
    init_tables();
    active_game = check_installation();
    return active_game != NO_GAME ? 0 : 2;
}

static int has_content(void *self, DWORD id) {
    (void)self;
    if (active_game == ROME) return id == 4760; // Rome Gold
    if (active_game != MEDIEVAL) return 0;
    if (id == 4700 /* Medieval II */) return 1;
    return id == 306541 /* Kingdoms */
        && installed(L"mods\\americas\\packs\\data_0.pack")
        && installed(L"mods\\british_isles\\packs\\data_0.pack")
        && installed(L"mods\\crusades\\packs\\data_0.pack")
        && installed(L"mods\\teutonic\\packs\\data_0.pack");
}

// Windows x64 passes the result address after 'this' for a returned CSteamID.
// Zero is an invalid ID. The local player has no online identity.
static uint64_t *no_id(void *self, uint64_t *out) {
    (void)self;
    *out = 0;
    return out;
}

static const char *language(void) { return "english"; }
static const char *player(void) { return "Player"; }
static const char *empty(void) { return ""; }
static uintptr_t offline(void) { return 0; }

// Every slot below is called through the Windows x64 ABI. Unused arguments
// are ignored. Calls returning strings or structures need their own handlers.
typedef void (*Method)(void);
#define SLOT(fn) ((Method)(fn))
enum { SLOT_COUNT = 40 };
typedef struct { Method slots[SLOT_COUNT]; } Table;
typedef struct { Table *table; } Interface;
static Table apps, user, friends, matchmaking, network, utils, client;
enum { APPS, USER, FRIENDS, MATCHMAKING, NETWORK, UTILS, CLIENT };
static Interface services[] = {
    { &apps }, { &user }, { &friends }, { &matchmaking }, { &network }, { &utils }, { &client }
};

static int same(const char *a, const char *b) {
    if (!a) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static void init_tables(void) {
    for (unsigned i = 0; i < sizeof services / sizeof *services; ++i)
        for (unsigned j = 0; j < SLOT_COUNT; ++j)
            services[i].table->slots[j] = SLOT(offline);
    apps.slots[4] = SLOT(language);
    apps.slots[6] = SLOT(has_content);
    user.slots[2] = SLOT(no_id);
    friends.slots[6] = SLOT(player);
    matchmaking.slots[12] = SLOT(no_id);
    matchmaking.slots[18] = SLOT(no_id);
    matchmaking.slots[19] = SLOT(empty);
    matchmaking.slots[24] = SLOT(empty);
    matchmaking.slots[35] = SLOT(no_id);
}

EXPORT void *SteamInternal_CreateInterface(const char *name) {
    return same(name, "SteamClient023") ? &services[CLIENT] : NULL;
}

EXPORT void *SteamInternal_FindOrCreateUserInterface(int handle, const char *name) {
    (void)handle;
    if (same(name, "STEAMAPPS_INTERFACE_VERSION008")) return &services[APPS];
    if (same(name, "SteamUser023")) return &services[USER];
    if (same(name, "SteamFriends018")) return &services[FRIENDS];
    if (same(name, "SteamMatchMaking009")) return &services[MATCHMAKING];
    if (same(name, "SteamNetworking006")) return &services[NETWORK];
    if (same(name, "SteamNetworkingUtils004")) return &services[UTILS];
    return NULL;
}

typedef struct {
    void (*initialize)(void **);
    uintptr_t generation;
    void *instance;
} Context;

EXPORT void **SteamInternal_ContextInit(Context *context) {
    if (!context->instance) {
        context->initialize(&context->instance);
    }
    return &context->instance;
}

EXPORT int SteamAPI_GetHSteamUser(void) { return 0; }
EXPORT int SteamGameServer_GetHSteamUser(void) { return 0; }
EXPORT int SteamInternal_GameServer_Init_V2(void) { return 2; }
EXPORT void *SteamInternal_FindOrCreateGameServerInterface(void) { return NULL; }
EXPORT void SteamAPI_Shutdown(void) { active_game = NO_GAME; }
EXPORT void SteamGameServer_Shutdown(void) {}
EXPORT void SteamAPI_RunCallbacks(void) {}
EXPORT void SteamGameServer_RunCallbacks(void) {}
EXPORT void SteamAPI_RegisterCallback(void) {}
EXPORT void SteamAPI_UnregisterCallback(void) {}
EXPORT void SteamAPI_RegisterCallResult(void) {}
EXPORT void SteamAPI_UnregisterCallResult(void) {}
