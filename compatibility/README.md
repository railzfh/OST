# Steam compatibility builds (`1797911173`, `1797451042`, `1794536281`, `1794424036`, `1792618285`)

This fork (`railzfh/OST`) tracks upstream `OpenSteam001/OpenSteamTool` main at
`2a08b0bfdc96c9e3f75df20f3f37bc8d8c09ee3a` and integrates source-level ABI
fixes, a true dynamic `dwmapi.dll` proxy, and exact-DLL metadata for five
verified Steam x64 builds.

## Installation

Close Steam before installing. Extract the `-Release.zip` archive directly into
the Steam root directory (for example `D:\software\steam`), merging folders.
It contains `dwmapi.dll`, `xinput1_4.dll`, `OpenSteamTool.dll`, and the entire
`opensteamtool` metadata directory. User configuration (`opensteamtool.toml`)
and Lua scripts (`config/lua`) are never bundled and remain untouched.

Use the `-Debug.zip` archive only for diagnostics; it adds PDB/ILK/EXP/LIB files
and enables verbose logging.

## Bundled exact-DLL metadata

| Steam Build | Component | DLL SHA-256 | NetPacket ABI | BuildSpawnEnvBlock ABI |
| --- | --- | --- | --- | --- |
| `1797911173` | `steamui.dll` | `8f56c8bc2de00ebc5768a3eedc3220a762f80a492d27a485f58e1379fb3c9145` | — | — |
| `1797911173` | `steamclient64.dll` | `86733271337f4da121be79dbf1112373ffe1dc96484e4f5d8882f4bdafe0a8b1` | `+0x10` / `+0x18` | 3-arg packed (`overlayGameId=+0x10`) |
| `1797451042` | `steamui.dll` | `b14ff6e7b5b28e64c18cbbd71a8e23cdbf0c6cf9fd4b35f5e1cdd792e3c9af21` | — | — |
| `1797451042` | `steamclient64.dll` | `ab7eded105e9c88bcd7a45fb34fc52a339ac99142725c53265ae98bf49f4d6b5` | `+0x10` / `+0x18` | 3-arg packed (`overlayGameId=+0x10`) |
| `1794536281` | `steamui.dll` | `2dfb0a5d50dd90667549cc7d413c7bfb0794c9af4ebaf08bf1cf7d938a11ea93` | — | — |
| `1794536281` | `steamclient64.dll` | `669fa08e259277fbf5a1dfe15ce88afe734e89151194304b44d92f418dcc985b` | `+0x10` / `+0x18` | 3-arg packed (`overlayGameId=+0x10`) |
| `1794424036` | `steamui.dll` | `5fdf0f7972ed7f6acb3949ec6dcd8a424e607a044a3e992bd3ffe8ebcf4d96f7` | — | — |
| `1794424036` | `steamclient64.dll` | `ebf46f84606e4dc49ebd551f6621f7ca5c19927d572a49f0aa4925ce9414096c` | `+0x10` / `+0x18` | 3-arg packed (`overlayGameId=+0x10`) |
| `1792618285` | `steamui.dll` | `cd9226db4e6c28942df70c22c0475d91fdd62cba5f100baae2d65af57cabb610` | — | — |
| `1792618285` | `steamclient64.dll` | `253e0a11a4415b38c78a42f7bdd6ecc426455f06c1ba6453a48090df3142dbbc` | `+0x10` / `+0x18` | Legacy 11-arg |

Do not rename a TOML for an unverified DLL hash.

## Source-level fixes included in this fork

1. **Packet payload layout (`src/Steam/NetPacket.h`)**
   - Verified builds (`1792618285`, `1794424036`, `1794536281`) store payload
     pointer at `+0x10` and length at `+0x18` (legacy builds use `+0x08`/`+0x10`).
   - `NetPacket::ForSteamClientHash` selects the verified layout by exact
     SHA-256 and preserves original packet pointers across all receive,
     replacement, RichPresence, and Cloud carrier paths.
2. **3-argument `BuildSpawnEnvBlock` ABI (`src/Steam/SpawnEnv.h`, `src/Hook/Hooks_Misc.cpp`)**
   - Starting in Steam `1794424036` (and unchanged in `1794536281`),
     `CUser::BuildSpawnEnvBlock` takes `(this, pPackedParams, env)` instead of
     11 arguments, with `SteamOverlayGameId` stored by value at
     `pPackedParams + 0x10`.
   - `Hooks_Misc::Install` selects `hkBuildSpawnEnvBlockPacked` for verified
     3-arg client hashes and restores `pParams->overlayGameId` after the
     original call returns, preserving OnlineFix Overlay GameID rewriting
     without corrupting the stack.
3. **Cache-first metadata loading (`src/Utils/SteamMetadata/RemoteToml.cpp`)**
   - Exact-SHA local cache files in `<Steam>/opensteamtool/` are loaded
     immediately (0 ms) before attempting remote mirror downloads, avoiding
     startup delays when GitHub/jsDelivr are unreachable and preventing remote
     mirrors from overwriting locally verified TOMLs.
4. **Clean shutdown (`ConfigFileWatcher`, `LuaFileWatcher`, `dllmain.cpp`)**
   - Watcher threads are detached cleanly during process exit to prevent
     `std::terminate` / `abort()` on Steam shutdown.
5. **True dynamic `dwmapi.dll` proxy (`src/dwmapi/`)**
   - Steam `1797451042` `steamui.dll` statically imports `dwmapi.dll!DwmSetWindowAttribute`.
     The old `/EXPORT:...=DWMAPI....` linker forwarders looped back onto the
     Steam-root proxy and failed with `ERROR_BAD_EXE_FORMAT (193)`
     (`Failed to load steamui.dll`). `dwmapi.dll` now loads the real
     `System32\dwmapi.dll` by full path and forwards all 103 exports through
     x64 jump thunks.

## Adapting future Steam updates locally

Run `tools/adapt_steam.py` (requires `pefile` and `capstone`):

```powershell
python tools/adapt_steam.py --steam-dir D:\software\steam
# Write new exact-hash TOMLs into compatibility/opensteamtool:
python tools/adapt_steam.py --steam-dir D:\software\steam --bundle
# Or install directly into Steam after shutting Steam down:
python tools/adapt_steam.py --steam-dir D:\software\steam --install
```

The script resolves all 7 `steamui` and 21 `steamclient` functions via masked
Capstone signatures, extracts all 6 IPC methods from MSVC x64 RTTI vtables, and
runs ABI guard assertions (`RepeatedFieldUint32_Add` 4-byte stride,
`CUtlMemoryGrow` 4-byte stride, `SendCallbackToPipe -> GetPipeClient`,
3-arg `BuildSpawnEnvBlock`, and `CNetPacket` `+0x10`/`+0x18`). If the new
`steamclient64.dll` hash is not yet registered in `src/Steam/NetPacket.h` or
`src/Steam/SpawnEnv.h`, add it and update the unit tests before cutting a new
release.

## Verification

CI and Release workflows execute:

```powershell
python tools/validate_steam_metadata.py
cl /nologo /std:c++20 /EHsc /W4 /WX /Isrc tools/tests/net_packet_test.cpp /Fenet_packet_test.exe
.\net_packet_test.exe
cl /nologo /std:c++20 /EHsc /W4 /WX /Isrc tools/tests/spawn_env_test.cpp /Fespawn_env_test.exe
.\spawn_env_test.exe
```

## Rollback

Close Steam, restore `OpenSteamTool.dll`, `dwmapi.dll`, and `xinput1_4.dll` from
your previous release backup, and remove only the newly added hash-specific
TOMLs under `<Steam>\opensteamtool\`.
