# Tracker Workspace

Single package — **no separate injector folder**.

```
TrackerWorkspace/
  executor/     # DLL: named pipe \\.\pipe\TrackerWorkspace, Luau, offsets
  launcher/     # TrackerWorkspace.exe — UI + Attach + Execute
  ui/           # HTML skin (optional / resources)
  offsets/      # offsets.json (update per Roblox version)
```

## Build
```bat
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Outputs:
- `build/executor/Release/executor.dll`
- `build/launcher/Release/TrackerWorkspace.exe`

Put `executor.dll` next to the exe (or embed via resources.rc id 200).

## Use
1. Start Roblox, join a place  
2. Run Tracker Workspace → **Attach**  
3. Write Lua → **Execute**

## Notes
- Hyperion may block remote threads (`0xC000071C`). Attach tries RtlCreateUserThread → CreateRemoteThread → hijack → APC.
- Execute needs `LuauLoadSig` / `LuaPcallSig` in `offsets/offsets.json` for your client version.


IPC: named pipe only — no HTTP, no localhost, no browser.
