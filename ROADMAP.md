# Tracker — next steps

## UI
Source of truth for look: https://trackerexecutor.netlify.app/
Standalone files: `ui/index.html`, `ui/styles.css`, `ui/app.js`
(Native Win32 launcher is temporary until WebView2 hosts this UI.)

## sUNC 100
Not possible until:
1. Inject starts DllMain without Hyperion kill (pipe online)
2. FakeDataModel + ScriptContext + lua_State resolved for current version
3. luau_load + pcall signatures/RVAs filled in offsets.json
4. `sunc_env.lua` injected into client global state

Site preview claims 60 sUNC unverified — do not advertise 100 until a real sUNC test passes.

## Offsets
Update `offsets/offsets.json` per Roblox `version-...` hash after every client update.
