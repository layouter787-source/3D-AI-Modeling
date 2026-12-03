# ADR-001: C++ standard and toolchain

Status: accepted (documents the existing setup).

## Decision
- C++17 (`cxx_std_17`, extensions off). Chosen because the Android NDK, GCC, Clang and MSVC all support it fully.
- CMake 3.20 or newer is the single build description. The Android module reuses it through the NDK toolchain
  (`A3D::Engine` is linked into `a3d_android`), so desktop and Android builds share one source list.
- Warnings are on for the engine target: `-Wall -Wextra -Wpedantic -Wconversion -Wshadow` (`/W4` on MSVC).
- Errors are values (`Result<T>`), not exceptions, so nothing crosses the JNI boundary as a C++ exception.
- CI builds Release and runs the tests. The same suite also passes under AddressSanitizer and UBSan when run locally;
  a CI job for it is proposed in `docs/ci/engine-core-with-sanitizers.yml` and takes effect once copied over
  `.github/workflows/engine-core.yml` (changing workflows needs a token with the `workflow` permission).

## Consequences
- C++20 features (concepts, ranges, `std::span`) are not available until this ADR is revisited.
- Sanitizer builds are desktop only; the Android native code is not sanitized.
