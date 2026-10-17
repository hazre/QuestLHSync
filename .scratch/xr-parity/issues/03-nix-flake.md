# 03: Nix flake for the XR app and the Linux driver

**What to build:** a plain flake shaped after `framexr/flake.nix` building `questlhsync-xr` and the SteamVR Linux driver (replacing the sniper-container builds), with a vendored `libmonado` derivation since nixpkgs lacks it.

**Blocked by:** None.

**Status:** ready-for-agent

- [ ] `nix build` produces a working `questlhsync-xr` and `driver_questlhsync.so`
- [ ] `nix develop` provides the build and test toolchain
- [ ] AppImage packing consumes flake outputs without rebuilding
