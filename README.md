NGG-FCLRendererPlugin
====

This is the **plugin application** for *Fold Craft Launcher*, *Zalith Launcher* and *Pojav·Glow·Worm* to use lightRenDererv1.

**lightRenDererv1** is a fork of **Krypton Wrapper / NG-GL4ES** by **BZLZHH** ([upstream](https://github.com/BZLZHH/NG-GL4ES)). Fork made by **sham**.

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

**AndroidX Core** by **Google**: [github](https://github.com/androidx/androidx)

What's more, this project also mentions [ANGLE](https://github.com/google/angle) by **Google**, but it does **NOT** provide it.

**(See [NG-GL4ES](https://github.com/BZLZHH/NG-GL4ES) to check what third-party components lightRenDererv1 is using)**

NGG Rust renderer core
====

This fork embeds a dependency-free Rust crate (`NGG/ngg-rs`) into
`libng_gl4es.so`. It keeps rendering visually identical to vanilla and does not
change Minecraft settings; it only adds internal fast paths:

* Direct GLSL 1.40-3.30 core -> GLSL ES 3.00 translation for the common core
  shader subset (glslang + SPIRV-Cross remains the fallback, including when the
  driver rejects a fast-path shader).
* Persistent content-addressed shader cache (memory, bundled table, disk) and
  driver program-binary cache.
* Lazy CPU mirror for array VBOs that live in real GLES 3 VBOs.
* Reduced log flush overhead and low-end device tier detection.
* GLES 3.0 sync objects (fences) resolved through glGetProcAddress, and
  glInvalidateFramebuffer/glInvalidateSubFramebuffer forwarded as discard
  hints for user FBOs.

Environment variables:

* `NGG_FASTPATH=0` disables the Rust fast paths (C fallback only).
* `NGG_CACHE_DIR=/path` overrides the shader/program cache directory.
* `NGG_DEVICE_TIER=0|1|2` overrides detected device tier (low/mid/high).

`tools/build_prebundle.py` builds `NGG/ngg-rs/prebundle.bin` from a cache
directory. The Rust crate is built automatically by CMake for Android ABIs
(`arm64-v8a`, `armeabi-v7a`, `x86_64`) when `cargo` is available (install the
matching target first, e.g. `rustup target add aarch64-linux-android`); set
`-DNGG_USE_RUST=OFF` to build the pure C renderer.
