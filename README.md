# Ink

[![BazelTest](https://github.com/google/ink/actions/workflows/bazel-test.yaml/badge.svg)](https://github.com/google/ink/actions/workflows/bazel-test.yaml)

The Ink library is a freehand stroke generation library. It produces smoothed,
modeled stroke shapes with brush effect shaders as mesh-based vector graphics.

This provides the core of the implementation of the Android Jetpack
[Ink](https://developer.android.com/jetpack/androidx/releases/ink) library.
While the implementation is well-tested, the developers of this library are not
currently making hard guarantees about interface stability.

## How to Build and Test

### Bazel

#### Prerequisites:

*   Bazel 7: https://bazel.build/install
*   Android NDK: https://developer.android.com/ndk/downloads
    *   Download and set `ANDROID_NDK_HOME` to point to it.
    *   Alternately use `sdkmanager` or Android Studio:
        https://developer.android.com/studio/projects/install-ndk
*   You may need to install libtinfo for clang
    *   `sudo apt-get install libtinfo5`

Ink can be built and tested from the repo root:

```shell
bazel test --config=linux ink/...
```

## Library Structure

Ink consists of a set of modules that can be used separately. You should only
need to include the parts of the library that you need. The basic dependency
structure is:

```
 ┌──────────┐ ┌───────┐
 │Rendering │ │Storage│
 └────┬─────┘ └──┬────┘
      │          │
      ▼          │
   ┌───────┐     │
   │Strokes│◄────┘
   └───┬───┘
       ▼
   ┌───────┐
   | Brush |
   └─┬────┬┘
     │    │
     │    ▼
     │ ┌────────┐
     │ │Geometry│
     │ └───┬────┘
     │     │
     ▼     ▼
 ┌─────┐ ┌─────┐
 │Color│ │Types│
 └─────┘ └─────┘
```

*   `color`: Color spaces, encoding, and format conversion.
*   `types`: Utility types; time, units, constants, small arrays.
*   `geometry`: Geometric types (point, segment, triangle, box, parallelogram,
    box accumulator), meshes, transforms, utility functions, and algorithms
    (intersection).
*   `brush`: Defines stroke styles and behaviors.
*   `strokes`: The primary `Stroke` data type and `InProgressStroke` builder.
*   `rendering`: Rendering utilities and backends for strokes, supporting
    `android.graphics.Mesh`, Skia, Metal, WebGPU, and OpenGL.
*   `storage`: Protobuf serialization utilities for `Stroke` and related types.

Other directories in this repository provide language bindings, build
configuration, and CI rather than direct C++ client APIs:

*   `jni`: Shared JNI helpers and the `libink.so` native library exposing Ink
    APIs to Android and JVM callers (such as Jetpack Ink).
*   `kmp`: Kotlin Multiplatform integration targets, including the combined
    C-ABI static library and headers for Kotlin/Native cinterop and WebAssembly
    (Embind) builds.
*   `patches`: Patches applied to external Bazel dependencies (such as Dawn) in
    `MODULE.bazel`.
*   `skia_user_config`: `@skia_user_config` local repository providing
    `SkUserConfig.h` and build flags required by the Bazel Skia dependency.
*   `.github`: GitHub Actions CI workflows.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for details on sending a PR.

## Contact

Use GitHub Issues to file feedback: https://github.com/google/ink/issues
