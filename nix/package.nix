# questlhsync-xr, the WiVRn/Monado desktop app. Sources and flags mirror scripts/build_wivrn.sh's host
# compile (its container build is for the AppImage). The OpenXR loader and libmonado are opened at
# runtime; their rpath entries let the app find them even outside the runtime's environment.
{
  lib,
  stdenv,
  makeWrapper,
  patchelf,
  SDL2,
  openxr-loader,
  monado,
  dejavu_fonts,
  src,
  bundled ? false,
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
  pname = "questlhsync-xr";
  inherit version;

  inherit src;
  sourceRoot = "source";

  buildInputs = [ SDL2 ];
  nativeBuildInputs = [
    makeWrapper
    patchelf
  ];

  buildPhase = ''
    g++ -O2 -std=c++17 -Wall -Wno-unused-function -pthread -static-libstdc++ -static-libgcc \
      -Ithird_party -Ithird_party/openxr -Ithird_party/stb -I${lib.getDev SDL2}/include \
      src/xr/xr_main.cpp src/driver/sync.cpp src/driver/net.cpp src/driver/gravity.cpp \
      -o questlhsync-xr \
      -ldl -L${lib.getLib SDL2}/lib -lSDL2
    echo built questlhsync-xr
  '';

  installPhase = ''
    install -Dm555 questlhsync-xr $out/bin/questlhsync-xr

    # WiVRn's launcher lists entries whose Categories contain X-WiVRn-VR and execs Exec from its own
    # environment, so pin the store path instead of relying on the app being in the server's PATH.
    install -d $out/share/applications $out/share/icons/hicolor/256x256/apps
    cat > $out/share/applications/questlhsync-xr.desktop <<EOF
    [Desktop Entry]
    Type=Application
    Name=QuestLHSync for WiVRn
    Comment=Aligns lighthouse trackers to a Steam Frame or Quest under WiVRn/Monado
    Exec=$out/bin/questlhsync-xr
    Icon=questlhsync-xr
    Categories=Utility;X-WiVRn-VR;
    Terminal=false
    EOF

    ${lib.optionalString bundled ''
      mkdir -p $out/lib
      for l in ${lib.getLib SDL2}/lib/libSDL2*${stdenv.hostPlatform.extensions.sharedLibrary} \
               ${lib.getLib openxr-loader}/lib/libopenxr_loader*${stdenv.hostPlatform.extensions.sharedLibrary} \
               ${lib.getLib monado}/lib/libmonado*${stdenv.hostPlatform.extensions.sharedLibrary}; do
        cp -L $l $out/lib/
      done
    ''}
  '';

  postFixup = ''
    rpath=$out/lib:${lib.getLib SDL2}/lib:${lib.getLib openxr-loader}/lib:${lib.getLib monado}/lib
    patchelf --set-rpath "$rpath" $out/bin/questlhsync-xr
    wrapProgram $out/bin/questlhsync-xr \
      --set QLHS_FONT_DIR ${dejavu_fonts}/share/fonts
    ${lib.optionalString (stdenv.buildPlatform.canExecute stdenv.hostPlatform) ''
      $out/bin/questlhsync-xr --icon $out/share/icons/hicolor/256x256/apps/questlhsync-xr.png
    ''}
  '';

  meta = with lib; {
    license = licenses.mit;
    platforms = platforms.linux;
    mainProgram = "questlhsync-xr";
  };
}
