# SteelEngine C++ style

Use this guide when writing or changing C++.
For small edits, match nearby code. Keep style cleanup in a separate change.

See the [shader style guide](SHADER_STYLE.md) for GLSL and shared headers.

## Naming

| Name | Style | Examples |
| --- | --- | --- |
| Types, functions, and namespaces | PascalCase | `BufferManager`, `CreateBuffer`, `BufferHelpers` |
| Source filenames | PascalCase | `BufferManager.hpp` |
| Fields, parameters, and variables | lowerCamelCase | `commandBuffer`, `imageIndex`, `buffers` |
| Enum values | `e` + PascalCase | `RenderMode::eHybrid` |
| Class and namespace constants | `k` + PascalCase | `kColorCount`, `kEngineName` |
| Local `constexpr` values for fixed settings | `k` + PascalCase | `kSamplerDescription` |
| Macros | UPPER_SNAKE_CASE | `DEFINE_ARRAY_FUNCTIONS` |

- Use plain field names like `context`.
- Add `_` to a parameter that shares a field's name, as in `context_`.
- Treat abbreviations like words in new names. Use `GetSpecularLut`, `sceneTlas`, and `frameUbo`.
- Use the engine's existing terms, like `imageIndex` for swapchain images and `frameIndex` for frame slots.

## Files and includes

- Use `.hpp` and `#pragma once` for headers.
- Put matching `.cpp` files in the subsystem's `Private/` folder.
- Write project include paths relative to `Source/`, such as `"Engine/Render/SceneRenderer.hpp"`.
- CMake includes [pch.hpp](../Source/pch.hpp) for you. Add direct includes for other headers you use.
- Use a forward declaration if the full type definition is unnecessary.

### Include order in `.cpp` files

1. The matching header, if there is one.
2. Standard library and system headers.
3. Third-party headers.
4. Other project headers.

Leave a blank line between groups. Keep related project headers together.

Keep any order a dependency requires. For example, define `STB_IMAGE_IMPLEMENTATION` before
including `stb_image.h`. See [ImageLoader.cpp](../Source/Engine/Filesystem/Private/ImageLoader.cpp).

## Declaration order

- Order class sections as `public`, `protected`, then `private`. Skip empty sections.
- In each section, put nested types and constants first, then fields, then methods.
- Put constructors and the destructor before other methods.
- Keep overloads together. Define methods in the same order as in the header.
- Put file-local helpers in `namespace Details` before the main definitions.
- Mark file-local functions and mutable state `static`.
- Use `struct` for data and simple values. Use `class` for objects with private state and a public API.

## Types and ownership

- Use `auto` when the initializer shows the type or the type adds little, as with iterators.
- Write out types that tell the reader something useful, like `vk::Extent2D`.
- In range-based loops, use `const auto&` to read, `auto&` to modify, and `auto` to copy.
- In indexed loops, choose an integer type that fits the index.
- Use `const` for local variables that keep their initial value.
- Use `std::unique_ptr` for objects on the heap with a single owner.
- Use `std::optional<T>` for a value that may be absent.
- For borrowed objects, use `T&` when the object is required and `T*` when it may be absent.
- Use the existing manager or owning wrapper for Vulkan resources.

## Formatting and comments

- Use [Source/.clang-format](../Source/.clang-format).
- Aim for 120 columns. Wrap where the arguments or expression are easy to read.
- Use [blank lines](BLANK_LINES.md) to separate steps and group related fields.
- Use `//` comments to explain why the code works this way or what it assumes.
- Give each `TODO` a clear next action.

## Assertions

- In Debug, [Assert](../Source/Utils/Assert.hpp) calls the standard `assert`.
- In Release, a failed check prints a message and execution continues.
