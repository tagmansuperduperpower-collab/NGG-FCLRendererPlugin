NGG-FCLRendererPlugin
====

This is the **plugin application** for *Fold Craft Launcher*, *Zalith Launcher* and *Pojav·Glow·Worm* to use lightRenDererv1.

**lightRenDererv1** is a fork of **Krypton Wrapper / NG-GL4ES** by **BZLZHH** ([upstream](https://github.com/BZLZHH/NG-GL4ES)). Fork made by **sham**.

Performance features (v56)
====

- **Native Minecraft visuals by default.** v56 keeps the full native render
  resolution: the resolution upscaler is **off** and does not touch textures,
  viewports or text. The optional spatial FSR-1-style upscaler (EASU + RCAS) is
  opt-in only, because lowering Minecraft's single world+GUI framebuffer makes
  text noticeably softer/pixelated.
- **Optional spatial upscaler + sharpening (FSR 1 style).** If explicitly
  enabled, the plugin detects Minecraft's main render framebuffer and renders it
  at a lower resolution, then runs an EASU upscale and RCAS sharpening pass
  before presentation. It is spatial only (Minecraft 1.20.1 provides no motion
  vectors or TAA history), so it is not FSR 3.1.
- **EGL swap hook.** The APK ships `lib/arm64-v8a/libEGL.so`, a thin shim that
  forwards to the system EGL library and drives per-frame perf hooks around each
  real `eglSwapBuffers` / `eglSwapBuffersWithDamageKHR`. It is picked up through
  the launcher's `SDL_EGL_LIBRARY` / `POJAVEXEC_EGL` handling. The shim source
  lives in `NGG/egl_shim/egl_shim.c`.
- **ADPF frame hints.** Uses Android's Dynamic Performance Framework (API 33+)
  to tell the scheduler the frame budget and report frame work duration.
- **Big-core affinity.** Pins the render thread to the fastest CPU cluster (the
  cores with the highest `cpu_capacity`).
- **Shader/JIT fixes.** Active vertex attribute tracking is rebuilt on every
  program (re)link and unused attributes are disabled, removing stale-state
  draws and the v51 FPS regression.
- **Leaner draw-call CPU path (v54).** GLSL-mode draws cache the previous
  fixed-pipeline customization resolution per program, unused vertex-attribute
  cleanup is skipped when the tracked enabled mask has no stale bits, and the
  per-draw texture-unit uniform scan only runs for the FBO-unbind workaround.
- **Zero-copy buffer hot paths (v55, fixed in v56).** Direct element draws
  (including instanced draws) use the real element VBO without a CPU index
  readback, and GPU-only array/element buffers map through native GLES 3
  `glMapBufferRange`/`glUnmapBuffer` instead of rebuilding and uploading a CPU
  mirror.
- **Fixes (v56).** Restored legacy `#version 100` shaders (fixed-pipeline
  Minecraft 1.12 and older) and fixed zero-offset direct element draws that
  fell back to non-indexed draws and garbled Minecraft 1.20.1 geometry/textures.

Tuning
====

Settings can be changed in the app ("Performance" section, restart the game to
apply). They are stored as integers in `/sdcard/NGG/config.json`:

| Key | Default | Meaning |
| --- | --- | --- |
| `upscale` | `0` | `1` opts into the resolution upscaler; `0` keeps native 100% visuals. |
| `upscale_scale` | `100` | Render scale percent, only used when `upscale=1` (`30`-`99`). |
| `upscale_sharpness` | `25` | RCAS sharpness percent (`25` = 0.25, range 0-200 = 0.0-2.0). |
| `adpf` | `1` | `1` enables ADPF frame hints, `0` disables. |
| `adpf_target_ms` | `10` | Target frame work duration in ms (4-33). |
| `bigcore` | `1` | `1` pins the render thread to the fastest CPU cluster, `0` disables. |

Environment overrides: `NGG_UPSCALE` (set 30-99 to force-enable at that scale),
`NGG_SHARPNESS`, `NGG_ADPF`, `NGG_BIGCORE`, `NGG_ADPF_TARGET_MS`.

Because v52 enabled the upscaler by default, v53 requires `upscale=1` as well as
a scale below 100; an old `upscale_scale=70` left in `config.json` is ignored
until you explicitly turn the switch on. The upscaler lowers the 3D scene and
GUI resolution together (Minecraft 1.20.1 draws both into the same framebuffer),
which is why it is off by default.

Recommended JVM arguments
====

The **Copy Recommended JVM Args** button in the app copies these flags:

```
-XX:+UseG1GC -XX:+ParallelRefProcEnabled -XX:MaxGCPauseMillis=100
-XX:+UnlockExperimentalVMOptions -XX:+DisableExplicitGC -XX:+AlwaysPreTouch
-XX:G1NewSizePercent=30 -XX:G1MaxNewSizePercent=40 -XX:G1HeapRegionSize=8M
-XX:G1ReservePercent=20 -XX:G1HeapWastePercent=5 -XX:G1MixedGCCountTarget=4
-XX:InitiatingHeapOccupancyPercent=15 -XX:G1MixedGCLiveThresholdPercent=90
-XX:G1RSetUpdatingPauseTimePercent=5 -XX:SurvivorRatio=32
-XX:+PerfDisableSharedMem -XX:MaxTenuringThreshold=1
-XX:ParallelGCThreads=4 -XX:ConcGCThreads=1
```

Paste them (one line) into the launcher's custom Java arguments field or the
instance's `jvmArgs`. The launcher sets `-Xms`/`-Xmx` itself and removes
`-XX:ActiveProcessorCount` from user arguments, so do not add those.
Zalith Launcher's per-instance `version.config` `jvmArgs` overrides the global
Java arguments; otherwise the global setting is used.

License
====

MIT License.

Please see [LICENSE](https://github.com/BZLZHH/NGG-FCLRendererPlugin/blob/main/LICENSE).

Third party components
====

Here are the third-party components that this plugin application is using (**NOT lightRenDererv1**):
[LICENSE](LICENSE)
**OkHttp** by **Square**: [github](https://github.com/square/okhttp)

**JSON-java** by **stleary**: [github](https://github.com/stleary/JSON-java)

**Markwon Core** by **Noties**: [github](https://github.com/noties/Markwon)

**Markwon Strikethrough Extension** by **Noties**: [github](https://github.com/noties/Markwon)

**Kotlin Standard Library** by **JetBrains**: [github](https://github.com/JetBrains/kotlin)

**Kotlin Coroutines Core** by **Kotlinx**: [github](https://github.com/Kotlin/kotlinx.coroutines)

**Kotlin Coroutines Android** by **Kotlinx**: [github](https://github.com/Kotlin/kotlinx.coroutines)

**AndroidX Core** by **AndroidX**: [github](https://github.com/androidx/androidx)

What's more, this project also mentions [ANGLE](https://github.com/google/angle) by **Google**, but it does **NOT** provide it.

**(See [NG-GL4ES](https://github.com/BZLZHH/NG-GL4ES) to check what third-party components lightRenDererv1 is using)**
