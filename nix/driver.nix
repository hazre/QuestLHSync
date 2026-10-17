# The SteamVR driver with the host's glibc (QLHS_HOST_BUILD in scripts/build_driver.sh): for a host
# SteamVR outside Valve's sniper container. Keeps driver/questlhsync's layout so `vrpathreg` can
# register $out/driver/questlhsync as-is.
{
  lib,
  stdenv,
  pkg-config,
  SDL2,
  src,
}:
let
  releaseLine = lib.head (
    lib.filter (l: lib.hasPrefix "#define QLHS_RELEASE" l) (lib.splitString "\n" (builtins.readFile "${src}/src/common/qlhs_status.h"))
  );
  version = builtins.head (
    builtins.match ''#define QLHS_RELEASE "([^"]+)".*'' releaseLine
  );
in
stdenv.mkDerivation {
  pname = "questlhsync-steamvr";
  inherit version;

  inherit src;
  sourceRoot = "source";

  nativeBuildInputs = [ pkg-config ];
  buildInputs = [ SDL2 ];

  buildPhase = ''
    OUT=driver/questlhsync/bin/linux64
    mkdir -p build/driver "$OUT"
    gcc -c -O2 -fPIC -w -DLPBYTE='uint8_t *' -include string.h \
      -Ithird_party/minhook/src third_party/minhook/src/hde/hde64.c -o build/driver/hde64.o
    g++ -shared -fPIC -O2 -std=c++17 -Wall -Wno-unused-function -pthread \
      -fvisibility=hidden -fvisibility-inlines-hidden -static-libstdc++ -static-libgcc -Wl,-z,nodelete -Wl,--exclude-libs,ALL -Wl,--version-script=src/driver/exports.map \
      -Ithird_party/openvr/headers -Ithird_party/minhook/src \
      src/driver/driver_main.cpp src/driver/sync.cpp src/driver/net.cpp src/driver/gravity.cpp \
      src/driver/relations.cpp src/driver/hook_linux.cpp build/driver/hde64.o \
      -o "$OUT/driver_questlhsync.so"
    cp third_party/openvr/bin/linux64/libopenvr_api.so "$OUT/"
    g++ -O2 -std=c++17 -Wall -Wno-unused-function -static-libstdc++ -static-libgcc \
      -Ithird_party/openvr/headers -Ithird_party/stb -I${lib.getDev SDL2}/include src/overlay/overlay_main.cpp \
      -L"$OUT" -l:libopenvr_api.so -L${lib.getLib SDL2}/lib -lSDL2 \
      -Wl,-rpath,\$ORIGIN:$out/driver/questlhsync/bin/linux64 -o "$OUT/QuestLHSync"
  '';

  installPhase = ''
    mkdir -p $out
    cp -r driver/questlhsync $out/
  '';

  meta = with lib; {
    license = licenses.mit;
    platforms = platforms.linux;
  };
}
