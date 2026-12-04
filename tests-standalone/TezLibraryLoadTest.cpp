/*
 * TezLibraryLoadTest.cpp — runtime check that a built tez_client library
 * exports exactly the 12 symbols the plugin resolves (same names and order
 * as TEZ_ABI_EXPORT_NAMES / FTezLibrary::Initialize).
 *
 * Usage:
 *   TezLibraryLoadTest.exe [path\to\tez_client.dll]
 * Default path: D:\Projects\Rust\tez\target\release\tez_client_cdylib.dll
 *
 * Exit codes: 0 PASS, 1 FAIL, 2 SKIPPED (library file not present — build it
 * with `cargo build --release -p tez-client-cdylib` first).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

int main(int argc, char** argv)
{
    const char* path = (argc > 1)
        ? argv[1]
        : "D:\\Projects\\Rust\\tez\\target\\release\\tez_client_cdylib.dll";

    DWORD pre = GetFileAttributesA(path);
    if (pre == INVALID_FILE_ATTRIBUTES)
    {
        printf("SKIPPED: '%s' not found. Build it first with\n"
               "  cargo build --release -p tez-client-cdylib\n", path);
        return 2;
    }

    HMODULE mod = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!mod)
    {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
        {
            printf("SKIPPED: '%s' not found. Build it first with\n"
                   "  cargo build --release -p tez-client-cdylib\n", path);
            return 2;
        }
        printf("FAIL: LoadLibraryEx('%s') failed (err=%lu) — wrong arch or "
               "missing dependency?\n", path, (unsigned long)err);
        return 1;
    }

    static const char* Names[12] = {
        "tez_client_connect",    "tez_client_destroy",     "tez_client_join_room",
        "tez_client_leave_room", "tez_client_send_input",  "tez_client_send_action",
        "tez_client_send_chat",  "tez_client_send_custom", "tez_client_poll_events",
        "tez_client_players",    "tez_client_peer_id",     "tez_client_state",
    };

    int missing = 0;
    for (int i = 0; i < 12; ++i)
    {
        FARPROC sym = GetProcAddress(mod, Names[i]);
        printf("  %-24s %s\n", Names[i], sym ? "OK" : "MISSING");
        if (!sym) missing++;
    }

    FreeLibrary(mod);
    printf(missing == 0 ? "RESULT: PASS (12/12 exports resolved)\n"
                        : "RESULT: FAIL (%d missing)\n", missing);
    return missing == 0 ? 0 : 1;
}
