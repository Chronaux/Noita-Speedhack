# Noita Speedhack

Experimental native speed control for the Windows version of Noita, with an in-game Lua interface. Target multiplier: 1–100×.

**Status:** alpha, not yet tested inside Noita. The multiplier is a request to the timing backend, not a guarantee of actual simulation speed.

## Installation

1. Download the `noita-speedhack.zip` build artifact from a successful [GitHub Actions build](https://github.com/Chronaux/Noita-Speedhack/actions).
2. Extract into the game's `mods` directory. The resulting path must be `Noita/mods/noita-speedhack/mod.xml`.
3. Start Noita, enable **Unsafe mods** and **Noita Speedhack**, then restart the game.
4. Disable VSync and external FPS caps if they prevent acceleration.

## Controls

| Key | Action |
|---|---|
| F6 | Show / hide panel |
| F7 | Previous speed preset |
| F8 | Next speed preset |
| F9 | Reset to 1× |
| Q | Toggle between 1× and last selected accelerated speed |

The in-game panel has a 1–100× slider, preset buttons and estimated actual simulation speed. The current speed and the last accelerated speed are saved in Noita's persistent mod settings whenever the speed changes, and restored on world initialization, including after death and game restart. First launch defaults to 1×. If you quit at 1×, the next launch stays at 1×; Q restores the previous accelerated speed. Q does not suppress any base-game action bound to the same key.

## Limitations

Noita ties simulation to frame updates. 100× would require approximately 6000 simulation updates per real second; CPU, rendering, frame pacing and the engine may cap actual speed much lower. Clock hooks and frame-wait scaling are experimental; no engine version compatibility is guaranteed. Other native timing mods may conflict. Save backups are recommended. To remove the mod, disable it and fully restart Noita.

The native DLL loads through LuaJIT FFI inside the game; it does not inject into other processes, use network access or require Cheat Engine. Unsafe mods are required because Noita restricts FFI otherwise. Single-player only.

## Build from source

Windows, Visual Studio 2022 C++ tools, CMake and Git are required. Noita is a 32-bit process.

```powershell
cmake -S . -B build -A Win32
cmake --build build --config Release
cmake --install build --config Release --prefix dist
```

Copy `dist/noita-speedhack` into `Noita/mods`. MinHook is fetched at build time and linked statically.

See [Noita modding documentation](https://noita.wiki.gg/wiki/Modding:_Lua_API) and [MinHook](https://github.com/TsudaKageyu/minhook).
