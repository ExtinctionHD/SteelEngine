# Blank lines

Use one blank line between steps or groups, even if a step is just one line.
Follow these rules in C++ and GLSL.

## Statements

- Separate steps such as preparing inputs, doing the work, and writing the result.
- Group matching assignments, calculations, and calls on related values, even when they are complex.
- Keep a call and its immediate result check together when they form one step.
- Give a complex calculation, condition, or setup its own group when it does a separate job.
- A long call, a lambda, or descriptor setup can be its own step, even if the next step uses its result.
- Keep an expression's continuation lines together and an inline lambda with its call.

```cpp
min -= center;
max -= center;

min *= scale;
max *= scale;

min += center;
max += center;
```

```glsl
const ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);

const vec4 color = imageLoad(sourceImage, pixel);

imageStore(targetImage, pixel, ApplyToneMapping(color));
```

## Control flow

- Put a blank line before an `if`, loop, or `#if` when it starts a new step.
- Keep an `if`, loop, or `#if` with the current group when it continues that step.
- Keep `else` next to the preceding branch.
- After an early-exit block, leave a blank line before the main path continues.
- Leave a blank line before the final `return` after several steps.
- Keep a short calculation and its `return` together.
- Keep an error message and the early `return` it explains together.
- Keep the first and last lines of a block next to the braces.

```cpp
if (!file)
{
    LogError("Could not open the file");
    return false;
}

const auto data = ReadFile(file);

Upload(data);

return true;
```

## Fields and declarations

- Keep fields together when they describe the same thing, even if their types differ.
- Leave a blank line between groups of fields. Keep a small record with one purpose compact.
- Separate fields from methods and nested types with a blank line.
- Leave a blank line between declarations of methods that do different jobs.
- Leave a blank line between function definitions.
- In a `.layout` file, keep each resource group together and leave a blank line between groups.
- Keep field order when changing spacing, especially in data shared by C++ and GLSL.

```cpp
struct FrameState
{
    uint32_t imageIndex = 0;
    vk::Image image;

    vk::CommandBuffer commandBuffer;
    vk::Fence completionFence;

    bool IsReady() const;
};
```
