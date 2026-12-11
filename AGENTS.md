# Agent Guidelines for Ink

Guidelines for Ink's cross-platform C++ library (relative module paths below
live under `ink/`). See `README.md` for overview and `CONTRIBUTING.md` for pull
request guidelines.

## Portability & Bazel

*   Code must build in GitHub Actions (`ubuntu-latest`, `macos-latest`) under
    `-std=c++20` (`.bazelrc`), using only deps and pinned APIs in `MODULE.bazel`
    (no C++23 features).
*   After editing `MODULE.bazel`, regenerate `MODULE.bazel.lock` with the
    `mod deps --lockfile_mode=update` command at the top of `MODULE.bazel`
    (matching `USE_BAZEL_VERSION` in `.github/workflows/bazel-test.yaml`;
    `.bazelrc` sets `--lockfile_mode=error`).
*   Explicitly `load()` C++ and proto rules in build files.

*   Targets with `FUZZ_TEST` must depend on
    `@fuzztest//fuzztest:fuzztest_gtest_main`.

## Code Style

*   Use prefixed Abseil macros (`ABSL_CHECK*`, `ABSL_LOG*`); unprefixed Abseil
    logging headers are disallowed to avoid downstream symbol collisions (e.g.,
    Chromium).
*   Avoid `-Wsign-compare` warnings.
*   Use `absl::string_view`; do not `#include <string_view>`.

## Proto Versioning (`storage/proto/brush_family.proto`)

Every message, field, and enum value requires `(ink.proto.message_min_version)`,
`(ink.proto.field_min_version)`, or `(ink.proto.enum_value_min_version)` from
`storage/proto/options.proto`: use `2147483647`
(`Version::kDevelopment().value()` in `brush/version.h`) while unreleased,
`0`..`Version::kMaxSupported().value()` once released. Keep C++
`CalculateMinimumRequiredVersion()` in sync
(`//ink/storage:brush_family_versioning_test` checks both).

## Building & Testing

*   Prefer targeted `bazel test` commands while iterating (CI runs
    `bazel test //ink/...`).

*   Reuse per-module `:type_matchers` and `:fuzz_domains` test helper libraries,
    and use `ink/storage:proto_matchers` (`EqualsProto` / `EquivToProto`).

## Architecture Overview

*   **Module layering:** `{rendering, storage}` → `strokes` → `brush` →
    `{color, geometry}`, `geometry` → `types` (downward dependencies may skip
    intermediate layers).
*   **Stroke generation pipeline:** `InProgressStroke` and `Stroke` share
    `StrokeShapeBuilder` (see
    `strokes/internal/brush_tip_extruder/line_mesh_generation.md` for
    `Geometry`'s triangulation and self-intersection algorithm):

    ```text
    InProgressStroke (strokes/in_progress_stroke.h: Start → EnqueueInputs → UpdateShape → FinishInputs → CopyToStroke)
    ├─▶ StrokeInputModeler (strokes/internal/stroke_input_modeler.h: real/predicted → stable/unstable ModeledStrokeInput)
    └─▶ StrokeShapeBuilder (strokes/internal/stroke_shape_builder.h: per-BrushCoat MutableMesh + outlines)
      ├─▶ BrushTipModeler (strokes/internal/brush_tip_modeler.h: BrushTip & BrushBehavior → fixed/volatile BrushTipState)
      └─▶ BrushTipExtruder (strokes/internal/brush_tip_extruder.h: mesh + StrokeOutlines, gaps/particles, volatile save/restore)
        └─▶ Geometry (strokes/internal/brush_tip_extruder/geometry.h: triangulation, simplification, self-intersection)
          └─▶ DerivativeCalculator (strokes/internal/brush_tip_extruder/derivative_calculator.h: derivatives & AA margins)
    ```

*   **Shader pipeline:** `rendering/webgpu/StrokeShader.wgsl` is the single
    shader source for WebGPU, Metal, and OpenGL ES—embedded directly for WebGPU
    (`:embedded_shaders`) and transpiled to Metal MSL (Dawn Tint) and GLES 3.00
    GLSL (Rust Naga `rendering/webgpu:wgsl_to_glsl_naga`, checked by
    `rendering/webgpu:generate_shaders_build_test`). SkSL helpers under
    `rendering/skia/common_internal/` are shared by the Skia C++ renderer and
    the Android `android.graphics.Mesh`/Canvas renderer (no direct Skia deps).
    Use `rendering/common/` for code shared across multiple renderers or shaders
    (even if not used by every single one).

### Binding for Ink Jetpack

Aggregated in `jni/` and `kmp/`:

*   **C-ABI (`*_native.{h,cc}`):** Wire new `*_native` targets into their
    package's `:cinterop` target; existing packages populate `:cinterop_headers`
    via `glob(["*_native.h"])`, so only a new package needs a new
    `:cinterop_headers` wired into `kmp:combined_headers`.
*   **JNI (Android/JVM):** Targets compiling against JNI headers omit the
    explicit JNI SDK dep on Android via `select`. New entry-point `*_jni`
    targets (not helper libraries) set `alwayslink = 1` and
    `tags = ["keep_dep"]` and wire into their package's `:jni` target (and
    `jni:android_no_proto_jni` or `:android_all_jni` for new packages); preserve
    `tags = ["keep_dep"]` (without `alwayslink`) on package aggregator targets
    (`:jni`, `:cinterop`, `:embind`). `jni/jni.lds` and
    `jni/exported_symbols.txt` restrict `libink.so` exports strictly to `Java_*`
    / `JNI_*`.
*   **KMP iOS cinterop & Wasm (Embind):** `ink/kmp:ink` (`cc_static_library`)
    depends unconditionally on `rendering/metal:cinterop` (`os:ios`), so it is
    iOS-only; `:combined_headers` merges `*_native.h` into `ink_cinterop.h`.
    Embind `*_native_embind.cc` bindings link into `ink/kmp:ink_kmp_wasm_bin`.
