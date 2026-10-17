{
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs =
    { self, nixpkgs }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      forEach =
        f:
        nixpkgs.lib.genAttrs systems (system: f (import nixpkgs { inherit system; }));
    in
    {
      packages = forEach (pkgs: rec {
        default = questlhsync-xr;
        questlhsync-xr = pkgs.callPackage ./nix/package.nix {
          src = self;
        };
        # SDL2, the OpenXR loader and libmonado copied into $out/lib, for AppImage packing and runtimes
        # without them installed.
        questlhsync-xr-bundled = pkgs.callPackage ./nix/package.nix {
          src = self;
          bundled = true;
        };
        # The SteamVR driver with the host's glibc (QLHS_HOST_BUILD): for a host SteamVR outside Valve's
        # container. Release AppImages still build through scripts/ inside the sniper SDK image.
        questlhsync-steamvr = pkgs.callPackage ./nix/driver.nix { src = self; };
      });

      devShells = forEach (pkgs: {
        default = pkgs.mkShell {
          inputsFrom = [ self.packages.${pkgs.system}.default ];
          packages = with pkgs; [
            gdb
            clang-tools
          ];
        };
      });

      checks = forEach (pkgs: {
        xr = self.packages.${pkgs.system}.questlhsync-xr;
        steamvr = self.packages.${pkgs.system}.questlhsync-steamvr;
        # tests/test_station_steadiness.sh without a shell: the steadiness layer is header-only
        steadiness = pkgs.runCommand "test-steadiness" {} ''
          ${pkgs.gcc}/bin/c++ -O1 ${self}/src/tools/steadiness_test.cpp -I${self}/src -o steadiness_test
          ./steadiness_test | tee $out
        '';
        # the offline gravity harness: green with "skip" lines while the banked fixtures are absent (docs/fixtures.md)
        gravity = pkgs.runCommand "test-gravity" {} ''
          ${pkgs.gcc}/bin/c++ -O1 ${self}/src/tools/gravity_test.cpp ${self}/src/driver/gravity.cpp \
            ${self}/src/driver/sync.cpp ${self}/src/driver/net.cpp -I${self}/src -ldl -pthread -o grav
          ./grav | tee $out
        '';
      });

      formatter = forEach (pkgs: pkgs.alejandra);
    };
}
