# SteelEngine

C++20 Vulkan renderer with hybrid rendering and path tracing.

## Renderer layout

- Frame orchestration — `Source/Engine/Render/Private/SceneRenderer.cpp`
- Render stages — `Source/Engine/Render/Stages/`
- GLSL shaders — `Source/Shaders/`

## Code style

- [C++ style](Docs/CODE_STYLE.md)
- [Shader style](Docs/SHADER_STYLE.md)
- Follow [blank lines and code grouping](Docs/BLANK_LINES.md) when writing or editing C++ and GLSL.

## Build

Run preset commands from the repository root. The Windows preset uses Visual Studio 2026 x64 and the Vulkan SDK.

| When | Command |
| --- | --- |
| Git submodules are missing | `git submodule update --init --recursive` |
| Configuring a new build tree | `cmake --preset vs2026` |
| Building Debug | `cmake --build --preset debug` |
| Building Release | `cmake --build --preset release` |

CMake collects source files at configure time. Reconfigure after adding, removing, or renaming `.c`, `.cpp`, `.h`, or `.hpp` files under `Source/`.

## Run

Launch `.\Debug\SteelEngine.exe` or `.\Release\SteelEngine.exe` with `Build/VS2026/` as the working directory. 
Engine paths starting with `~/` resolve there. Editing files through the build tree's `Shaders/`, `Assets/`, or `Config/` links changes the source files in the repository.

## Verification

- **Rendering changes.** Exercise the affected scene and render mode. GLSL compiles at runtime. Rebuild the engine if a changed shader header is also included by C++.
- **GPU data layout.** When changing the layout of a shared structure, such as those in `Source/Shaders/Common/Common.h`, check member offsets and array strides against the consuming shader block.
- **Descriptor changes.** Find the GLSL declaration in the shader or an included `.layout` file, then check the C++ resource bound by its reflected name.

The project has no first-party automated test target. Report the relevant checks performed and any gaps.
