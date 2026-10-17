# Plain flake, framexr shape

`flake.nix` follows `framexr/flake.nix`: plain outputs, `callPackage nix/package.nix`, a system-deps and a
bundled variant (SDL2, the OpenXR loader and libmonado copied into `$out/lib` for AppImage packing), dev
shell via `inputsFrom`, `checks`, alejandra formatting. The bundled variant resolves the other half of the
original problem: `libmonado` is not in nixpkgs as its own attribute, but nixpkgs' `monado` package ships
`libmonado.so.25` (verified in its output), so no vendored build is needed — the app's rpath references it.
The flake builds `questlhsync-xr` and the SteamVR driver with the host compiler (upstream's
`QLHS_HOST_BUILD` path); release AppImages still go through `scripts/` inside Valve's sniper image, which a
Nix build cannot produce (SteamVR's runtime glibc). Supersedes the retired stack's flake-parts-plus-makeself
decision: upstream already ships an AppImage installer, so the .run installer was dropped with it.

