// Run from a complete English GOG + REX or M2EX installation. No game code runs.
// A failing check returns its line number as the process exit code.
#include "adapter.c"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

static unsigned initializations;

static void get_apps(void **instance) {
    ++initializations;
    *instance = SteamInternal_FindOrCreateUserInterface(0, "STEAMAPPS_INTERFACE_VERSION008");
}

int test(void) {
    // This test executable must never be accepted as a game.
    CHECK(SteamInternal_SteamAPI_Init(NULL, NULL) != 0);
    CHECK(!has_content(NULL, 4700));
    CHECK(!has_content(NULL, 4760));
    CHECK(!check_files(L"medieval2.exe") && !check_files(L"RomeTW.exe"));
    Game rome = check_files(L"REX.exe");
    Game medieval = check_files(L"M2EX.exe");
    CHECK((rome == ROME && !medieval) || (medieval == MEDIEVAL && !rome));
    active_game = rome ? rome : medieval;

    Context context = {get_apps, 0, NULL};
    Interface *app = *SteamInternal_ContextInit(&context);
    CHECK(app && app == *SteamInternal_ContextInit(&context));
    CHECK(initializations == 1);
    CHECK(!SteamInternal_FindOrCreateUserInterface(0, "STEAMAPPS_INTERFACE_VERSION009"));
    CHECK(!SteamInternal_CreateInterface(NULL));

    typedef int (*HasContent)(void *, DWORD);
    HasContent check = (HasContent)app->table->slots[6];
    CHECK(check(app, 4760) == (active_game == ROME));
    CHECK(check(app, 4700) == (active_game == MEDIEVAL));
    CHECK(check(app, 306541) == (active_game == MEDIEVAL));
    CHECK(!check(app, 4770)); // Alexander is separate from Rome Gold.
    CHECK(!check(app, 0));
    CHECK(!check(app, 4701));

    Interface *local = SteamInternal_FindOrCreateUserInterface(0, "SteamUser023");
    CHECK(local && local->table->slots[1] == SLOT(offline));
    uint64_t id = 42;
    typedef uint64_t *(*GetId)(void *, uint64_t *);
    CHECK(((GetId)local->table->slots[2])(local, &id) == &id);
    CHECK(id == 0);
    CHECK(SteamInternal_GameServer_Init_V2() != 0);
    SteamAPI_Shutdown();
    CHECK(!check(app, 4700) && !check(app, 4760));
    return 0;
}
