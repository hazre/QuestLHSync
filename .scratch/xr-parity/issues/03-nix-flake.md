# 03: Nix flake for the XR app and the Linux driver

**What to build:** a plain flake shaped after `framexr/flake.nix` building `questlhsync-xr` and the SteamVR Linux driver (host-build path), with the runtime-deps facts settled: nixpkgs' `monado` already ships `libmonado.so.25`, so nothing needs vendoring.

**Blocked by:** None.

**Status:** done

- [x] `nix build` produces working `questlhsync-xr` and `driver_questlhsync.so` (+ bundled and driver derivations)
- [x] `nix develop` provides the build and test toolchain (inputsFrom + gdb/clang-tools)
- [ ] AppImage packing consumes flake outputs without rebuilding (left to a release-automation pass)
