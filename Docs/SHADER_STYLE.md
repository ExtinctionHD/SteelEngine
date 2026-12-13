# SteelEngine shader style

This guide covers GLSL and headers shared with C++. For small edits, match nearby code.

Use the [shader templates](../Source/Shaders/Template/) as examples.

## File structure

- Use stage extensions like `.vert`, `.frag`, `.comp`, and `.rgen` for entry points.
- Use `.glsl` for shared code.
- Write include paths relative to `Source/Shaders/`.
- Put shared resources, push constants, and stage inputs and outputs in `.layout` files.
- Keep an interface used by just one shader in its stage file.

### Stage file order

1. `#version 460` and the required extensions.
2. `Common/Stages.h`, the `SHADER_STAGE` define, and the matching `#pragma shader_stage`.
3. Feature defines, before the files that use them.
4. Common includes, then the pass's `.layout`, then its helper `.glsl` files.
5. Local declarations and helpers, then `main()`.

- Separate the stage setup, feature defines, and include groups with blank lines.

### Shared files

- Use an include guard in shared `.glsl` files.
- Define `SHADER_LAYOUT` at the top of a `.layout` file.
- In helpers, include the layout inside `#ifndef SHADER_LAYOUT`.
- Keep any fallback stage and empty `main()` inside `#ifndef SHADER_STAGE`.

## Resource layout

1. Compute workgroup settings, when needed.
2. Shared resources in set 0.
3. Per-frame resources in set 1.
4. Push constants.
5. Stage inputs and outputs.

- Name workgroup size specialization constants `LOCAL_SIZE_X`, `LOCAL_SIZE_Y`, and `LOCAL_SIZE_Z`.
- Within each set, list resources in binding order.
- Put stage-specific declarations under the matching `#if SHADER_STAGE == ...`.
- Match the layout and reflected resource names in C++.

## Naming and formatting

| Name | Style |
| --- | --- |
| Types and helper functions | PascalCase |
| Variables and fields | lowerCamelCase |
| Macros and global constants | UPPER_SNAKE_CASE |
| Stage inputs and outputs | `in` and `out` prefixes, as in `inTexCoord` and `outNormal` |

- Keep entry point and built-in names as GLSL defines them.
- Indent with four spaces.
- Use [blank lines](BLANK_LINES.md) to separate steps and group related fields.
- Put function and control-flow braces on their own lines.
- Write `if (condition)` with a space.
- Keep a short buffer block on one line if it reads well.
- Put each member of a longer buffer block on its own line.
- Use `0`, `1`, and `2` for integers.
- Use `0.0`, `1.0`, `2.0`, and `0.5` for floats, including float vector and matrix components.
- Use `const` for local variables that keep their initial value.

## Preprocessor indentation

- Align `#if`, `#ifdef`, and `#ifndef` with the surrounding code.
- Align `#elif`, `#else`, and `#endif` with the opening directive.
- Indent each branch by four spaces, including nested branches.
- Keep a file's include guard at the left margin. The guard adds no indentation to the rest of the file.

## C++ interface checks

- Put shared types in [Common/Common.h](../Source/Shaders/Common/Common.h).
- Keep C++ code inside `__cplusplus` guards.
- When changing a shared type, check member offsets and array strides against the shader block.
- Rebuild any C++ target that includes the changed header.
- When changing a descriptor, check its GLSL declaration and the C++ resource bound to its reflected name.
- When changing stage inputs or outputs, check types and locations at both ends.
- Run the affected scene and render mode to compile the shader at runtime.
