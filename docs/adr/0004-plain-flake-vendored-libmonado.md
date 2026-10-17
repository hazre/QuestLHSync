# Plain flake with vendored libmonado

`flake.nix` follows `framexr/flake.nix`: plain outputs, `callPackage
nix/package.nix`, a system-deps and a vendored variant, dev shell via
`inputsFrom`, `checks.build`, alejandra formatting. Builds `questlhsync-xr`
and the SteamVR Linux driver (replacing the sniper-container builds); AppImage
packing stays a script step fed by flake outputs. `libmonado` is not in
nixpkgs, so the flake builds it from the Monado source. Supersedes the retired
stack's flake-parts plus makeself decision: upstream already ships an AppImage
installer, so the .run installer was dropped with it.
