lightRenDererv1
====

**lightRenDererv1** is a fork of **Krypton Wrapper** *(aka NG-GL4ES)* by **BZLZHH**, which itself is a fork from [gl4es](https://github.com/ptitSeb/gl4es) and [gl4es-114-extra](https://github.com/PojavLauncherTeam/gl4es-114-extra).

Original project by **BZLZHH** (and **ptitSeb** for gl4es). Fork made by **sham**. 

Features (v57)
====

- **Hardware auto-detect + tier tuning (v57):** detects GPU family/Adreno
  series, SoC/board, RAM, CPU cores, GLES version and Vulkan loader level;
  classifies low (Snapdragon 6/6s/4xx and below, Adreno 610 and below, 4 GB),
  mid (6-8 GB / Snapdragon 7) and high (Adreno 7xx+, flagship). Low tier uses
  a 14 ms ADPF target by default (mid 12, high 10) and half-sized shader and
  program-binary memory caches on 4 GB devices.
- **F3 brand:** `lightRenDererv1 plugin by sham/Shampoo` in bright white
  (`GL_RENDERER` carries the white color codes, `GL_VENDOR` stays `sham`).

1. Capability to handle more advanced shaders;  
2. Capability to run Minecraft in almost all versions;
3. More advanced OpenGL features;
4. Fast-path GLSL conversion, program-binary and shader caches, lazy VBO mirror, uniform location cache and sync fences;
5. **Native visuals by default** (v53): the optional **spatial FSR-1-style upscaler (EASU + RCAS)** is off by default, so full native resolution and GUI text stay untouched. Explicitly enable it with `upscale=1` (or set env `NGG_UPSCALE=70`) if you prefer FPS over sharpness. It runs in an EGL swap shim shipped as `libEGL.so` next to `libng_gl4es.so`;
6. ADPF frame hints and big-core render-thread affinity for low-end phones;
7. Rebuilt vertex-attribute tracking on every link (prevents stale attribute state);
8. **Zero-copy buffer hot paths (v55, fixed v56)**: direct and instanced element draws stay on the real element VBO without a CPU index readback, and GPU-only array/element buffers use native GLES 3 `glMapBufferRange` / `glUnmapBuffer` instead of building a CPU mirror. v56 keeps legacy `#version 100` FPE shaders unchanged and keeps zero-offset element draws indexed.

**Note:** the upscaler is spatial (FSR 1 style). Minecraft 1.20.1 has no motion vectors or TAA history, so temporal FSR 3.1 is not possible.

Performance settings
====

Edit in the plugin app's Performance section, or write integers to `/sdcard/NGG/config.json`:

- `upscale`: `0` default; `1` opts into the resolution upscaler. `0` keeps native 100% visuals.
- `upscale_scale`: `100` default; only used when `upscale=1`; `30`-`99` sets render scale.
- `upscale_sharpness`: `25` default (percent, `25` = 0.25; 0-200 = 0.0-2.0).
- `adpf`: `1` default; `0` disables ADPF frame hints (Android 13+).
- `adpf_target_ms`: `0` (auto) default; `0` = 14/12/10 ms for low/mid/high tier, or explicit 4-33 ms.
- `bigcore`: `1` default; pins the render thread to the highest-capacity CPU cluster.

Restart Minecraft after changing these. Environment overrides are also
available: `NGG_UPSCALE`, `NGG_SHARPNESS`, `NGG_ADPF`, `NGG_BIGCORE`,
`NGG_ADPF_TARGET_MS`.

An old v52 `upscale_scale=70` is ignored in v53 unless `upscale=1` is also set.
When enabled, the GUI (drawn into the same main framebuffer in 1.20.1) is
upscaled too, so text looks softer; that is why it is opt-in only.

Recommended JVM arguments (copy from the app button):

```
-XX:+UseG1GC -XX:+ParallelRefProcEnabled -XX:MaxGCPauseMillis=100 -XX:+UnlockExperimentalVMOptions -XX:+DisableExplicitGC -XX:+AlwaysPreTouch -XX:G1NewSizePercent=30 -XX:G1MaxNewSizePercent=40 -XX:G1HeapRegionSize=8M -XX:G1ReservePercent=20 -XX:G1HeapWastePercent=5 -XX:G1MixedGCCountTarget=4 -XX:InitiatingHeapOccupancyPercent=15 -XX:G1MixedGCLiveThresholdPercent=90 -XX:G1RSetUpdatingPauseTimePercent=5 -XX:SurvivorRatio=32 -XX:+PerfDisableSharedMem -XX:MaxTenuringThreshold=1 -XX:ParallelGCThreads=4 -XX:ConcGCThreads=1
```

Paste into the launcher's Java arguments or the instance `jvmArgs`. The
launcher manages `-Xms`/`-Xmx` and `-XX:ActiveProcessorCount`; leave them out.

Build
====

CMake

The EGL shim (`libEGL.so`) is built from `NGG/egl_shim/egl_shim.c` and placed in
the APK's `lib/arm64-v8a/` together with `libng_gl4es.so`.

License
====

[gl4es](https://github.com/ptitSeb/gl4es): MIT License  
[gl4es-114-extra](https://github.com/PojavLauncherTeam/gl4es-114-extra): MIT License  
This Project (for modified code): MIT License  
License file: [LICENSE](https://github.com/BZLZHH/NG-GL4ES/blob/main/LICENSE).

Third-party components
====

**SPIRV-Cross** by **KhronosGroup** - [Apache License 2.0](https://github.com/KhronosGroup/SPIRV-Cross/blob/master/LICENSE): [github](https://github.com/KhronosGroup/SPIRV-Cross)  
**glslang** by **KhronosGroup** - [Various Licenses](https://github.com/KhronosGroup/glslang/blob/main/LICENSE.txt): [github](https://github.com/KhronosGroup/glslang)  
**cJSON** by **DaveGamble** - [MIT License](https://github.com/DaveGamble/cJSON/blob/master/LICENSE): [github](https://github.com/DaveGamble/cJSON)  
Some code is from MobileGlues.

Sponsor
====

**ptitSeb (gl4es)**: [paypal](https://paypal.me/0ptitSeb)  
~~**PojavLauncherTeam (gl4es-114-extra)**: [patreon](https://patreon.com/pojavlauncher)~~ (Discontinued)
