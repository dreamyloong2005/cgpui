# Shaders

For application-defined rectangle effects, see [Custom effects](custom-effects.md).
They use a separate packager and do not change the built-in outputs below.

Shaders are written in [Slang](https://shader-slang.org): the Vulkan
pipelines in `src/renderer/vulkan/shaders/*.slang`, the Metal renderer's in
`src/renderer/metal/shaders/{cgpui_metal,cgpui_scene}.slang`, and shared helpers in
`src/renderer/shaders/cgpui_shared.slang`. The build does not compile them.
After editing one, run

```bash
python scripts/dev/compile_shaders.py           # writes the outputs below
python scripts/dev/compile_shaders.py --check   # exit 1 if one is stale
python scripts/dev/compile_shaders.py --metal   # Metal outputs only (no spirv-val)
python scripts/dev/compile_shaders.py --dxil    # DX12 primitive outputs
python scripts/dev/compile_shaders.py --scene --check  # just the optional G1 programs
```

with `slangc` and `spirv-val` from the Vulkan SDK (`VULKAN_SDK`, or `SLANGC` /
`SPIRV_VAL`; 2026.1 in SDK 1.4.341.1 here), and commit the outputs with the
sources:

- `src/renderer/vulkan/generated/<pipeline>_spirv.inc`: SPIR-V 1.3,
  validated for Vulkan 1.1, included by `vulkan_*_shader_binaries.cpp` or the optional G1 pack;
- `src/renderer/metal/generated/<function>.metal`: one Metal source per
  function (slangc gives every entry point of one compile all global
  parameters), embedded by `packages/renderer-metal/build.mcpp` or `packages/scene-pass/build.mcpp`.
- `src/renderer/dx12/generated/{rounded_rect,text,image,box_shadow,backdrop_blur,scene}_dxil.inc`: DXIL shader
  model 6.0, compiled from the same Slang sources with `CGPUI_CLIP_Y_UP=1`, `CGPUI_DX12=1` and
  checked with `dxc -dumpbin` (`DXC` or the Vulkan SDK). The focused
  `compile_dx12_shaders.py` helper is included by the default/`--check` command;
  `--dxil --check` validates just this experimental slice. No runtime DXC is used.
  Backdrop shaders use explicit DX12 texture/sampler bindings because the current
  Slang combined-sampler `Load` lowering emits an invalid HLSL overload. Vulkan
  retains its combined sampler and the same filter/composite mathematics.

Each output names its Slang sources with a hash of their text (FNV-1a 64,
LF line ends);
`tests/architecture/shader_source_structure_test.cpp` fails when a source
changed after its output was written. Arch Linux has no slangc package:
compile on Windows, or install the Vulkan SDK for Linux.

The Vulkan renderer asks for Vulkan 1.1, the version SPIR-V 1.3 needs:
slangc's SPIR-V backend starts at 1.3 (it warns that 1.0 to 1.2 are not
supported, or goes through GLSL with `-emit-spirv-via-glsl`, which is not
used). `vulkan_instance_surface.cpp` refuses a Vulkan 1.0 loader and
`vulkan_physical_device.cpp` skips devices below 1.1.

The [G1 pass](scene3d.md) has a separate producer package. Its two Metal
entries and its DXIL and SPIR-V arrays were generated with Vulkan SDK
slangc `2026.1-52-gc8ddf20bb`. Use `--scene` to avoid rewriting ordinary
UI shaders. Checking MSL generation is not native Metal validation.

The eight ordinary Metal outputs were last generated on macOS with slangc 2026.1 (the
`shader-slang/slang` v2026.1 release, macOS arm64) and `--metal`. That
slangc rejects `fwidth` for the Metal target, so
`src/renderer/shaders/cgpui_box_shadow.slang` spells the pixel width with
`ddx` / `ddy` (`derivative_pixel_width`, the same value).
