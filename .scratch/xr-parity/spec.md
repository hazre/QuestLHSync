# Spec: XR parity on the upstream linux-support base

Status: ready-for-agent

## Problem Statement

QuestLHSync's `linux-support` branch brings the SteamVR driver and the
`questlhsync-xr` desktop app to Linux, but the WiVRn/Monado path is missing the
two features the SteamVR driver has always had: base-station steadiness
(averaged placement with moved-station detection) and gravity levelling of the
reference frame. There is also no Nix packaging, so on NixOS the app must be
built by hand.

## Solution

Evolve `questlhsync-xr` in place on top of the `linux-support` branch, merged
with current master: add station steadiness over repeated `lighthousedb.json`
readings with a persisted `stations.json` anchor, port the driver's hidraw
gravity levelling into the app, and add a Nix flake shaped after
`framexr/flake.nix` that builds the XR app and the SteamVR Linux driver,
including a vendored `libmonado`. Everything upstream already decided — the
per-OS hooking, the transport (`net.cpp`), the SDL2 dashboard and AppImage
installer — is inherited untouched; we only add the missing pieces.

## User Stories

1. As a WiVRn player, I want alignment to start from my saved reference frame,
   so that I am lined up within seconds of connecting.
2. As a player with two base stations, I want the reference frame leveled to
   gravity and kept across sessions, so that trackers don't sit sideways or on
   the floor. (Quest 3 with two base stations is the supported hardware.)
3. As a player whose tracker layout changed, I want the app to detect a moved
   station and rebuild the reference frame, so that I don't have to reset
   anything by hand.
4. As a player with a jiggly runtime feed, I want station placement averaged,
   not chased, so that the frame doesn't wobble.
5. As a NixOS player, I want a flake package plus dev shell, so that install
   and hacking use one entry point.
6. As a maintainer, I want the steadiness and leveling code shared with the
   SteamVR driver where possible, so that a fix in one place helps both.
7. As a tester without hardware handy, I want to replay recorded sightings,
   poses, and accelerometer data through the app's solver, so that alignment
   and leveling are verifiable offline.

## Implementation Decisions

- Base is `linux-support` merged with master v1.26 (multi-headset selection
  and per-headset memory), following the branch's own "Synced with master"
  convention.
- The app keeps upstream's architecture: `net.cpp` + `sync.cpp` on a worker
  thread, poses over `XR_MNDX_xdev_space`, stations from SteamVR's
  `lighthousedb.json`, offset applied through libmonado. No transport rewrite:
  standalone Asio is not adopted, since upstream already unified the transport
  between driver and app (ADR 0004 superseded; the daemon architecture of the
  retired `integrate-monado-wivrn` stack is not carried over).
- Station steadiness reuses the SteamVR driver's semantics (average, don't
  chase; a second outlier means the station moved) applied to successive
  `lighthousedb.json` re-reads while SteamVR runs, and to the app's own
  `stations.json` anchor otherwise. The in-headset overlay is out of scope:
  upstream ships the page as a desktop window only, and we keep parity, not
  invention.
- Gravity levelling is a direct port of the driver's `gravity.cpp` hidraw
  Watchman ingest (same packet decoding, same Kalman, same receiver
  calibration files), driver-independently of the runtime.
- Packaging is a plain flake following `framexr/flake.nix`: `callPackage
  nix/package.nix`, a system-deps and a vendored variant, dev shell via
  `inputsFrom`, `checks.build`, alejandra. `libmonado` is not in nixpkgs, so
  the flake builds it. AppImage packing stays a script step fed by flake
  outputs.
- The retired `integrate-monado-wivrn` workspace stays as read-only reference
  (tests, HID tooling, fixtures) until the ports land, then is abandoned.

## Testing Decisions

- One seam: the solver's pose-in / transform-out boundary, plus the
  steadiness layer's readings-in / stations-out boundary.
- Station steadiness is tested with scripted successive readings: an outlier
  is absorbed, a repeated outlier moves the frame.
- Gravity leveling is tested by replaying the banked accelerometer capture
  (rest-motion-rest) through the ported decoder; `capture_hid.py`,
  `replay_hid.py`, and `pull_calib.py` come over from the retired stack.
- The harness runs the whole loop with no hardware; findings from live
  shakedowns land in the ticket, not the spec.

## Out of Scope

- Anything upstream already ships: transport design, dashboard drawing,
  AppImage installer, SteamVR-on-Linux hooking.
- In-headset overlay; the status SHM bridge; the makeself installer; the
  standalone-Asio transport; a from-scratch daemon split.
- Any change to the Quest module or Frame package; macOS; Flatpak packaging.

## Further Notes

- `stations.json` remains the cross-run anchor: the reference frame the solver
  aligns to, per the glossary.
- The runtime floor is unchanged from upstream: WiVRn or Monado 25.0+, not the
  WiVRn Flatpak; the OpenXR loader and libmonado are found at runtime from the
  active runtime manifest (`MND_libmonado_path`).
