# Windows native build (VS 2026)

On Windows, configure and build with **Visual Studio 2026** (CMake generator `Visual Studio 18 2026`, platform toolset **v145**). Do not use VS 2022 (`Visual Studio 17 2022` / v143) for this repo.

Install path on this machine is typically:

`C:\Program Files\Microsoft Visual Studio\18\Community`

VS 2022 is a separate install (`...\2022\Community`) and cannot build v145 projects.

## Commands

Prefer CMake CLI (picks the generator's MSBuild, not whichever IDE is open):

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

Optional Dawn:

```powershell
cmake -S . -B build-dawn -G "Visual Studio 18 2026" -A x64 -DWEBGPU_BACKEND=DAWN
cmake --build build-dawn --config Release
```

## Open the `.sln` in the right IDE

If you build from the Visual Studio UI:

- Open `build/quake-tech.sln` with **Visual Studio 2026** (`...\18\...`). CMake names the solution from `project(quake-tech)`. An older `build/pvs.sln` is not regenerated and omits the `_cpu` projects.
- **Do not** open or Rebuild in **Visual Studio 2022** (`...\2022\...`).

File Explorer: right-click `quake-tech.sln` → Open with → Visual Studio 2026. Or start VS 2026 first, then File → Open → Project/Solution.

## MSB8020 / missing v145

Symptom: rebuild log shows

`C:\Program Files\Microsoft Visual Studio\2022\...\MSBuild\...` **and** `Platform Toolset = 'v145'`.

That means a **VS 2026-generated** tree is being built with **VS 2022** MSBuild. Retargeting to v143 is the wrong fix for this repo.

Fix:

1. Close Visual Studio 2022.
2. Open the same `.sln` in **Visual Studio 2026**, or run `cmake --build <build-dir> --config <Config>`.
3. If C++ tools are missing in VS 2026, install the **Desktop development with C++** workload (v145) via the VS Installer.
4. Only reconfigure if the cache used another generator: delete the build dir, then `cmake -S . -B build -G "Visual Studio 18 2026" -A x64`.

User-facing build steps: root [README.md](../../README.md).
