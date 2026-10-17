# Build on upstream linux-support, not the from-scratch daemon

Two Linux implementations existed: upstream's `linux-support` branch (SteamVR
driver port plus `questlhsync-xr` for WiVRn/Monado) and our
`integrate-monado-wivrn` stack (a from-scratch daemon over v1.19 with its own
transport, status bridge, dashboard, and installer). We build on the upstream
branch and add only its admitted gaps: station steadiness, gravity levelling,
and Nix packaging. Chose upstream's shape because the branch is maintained and
synced with master by its author, already proves the risky seams live
(`XR_MNDX_xdev_space` poses, libmonado offset, cross-platform `net.cpp`), and a
small diff against it keeps future "Synced with master" merges cheap.

## Considered Options

- Rebase the 20-commit daemon stack onto `linux-support`: heavy conflicts in
  `net.cpp`, `gravity.cpp`, `driver_main.cpp`, the installer — two competing
  implementations of the same files.
- Keep the daemon stack and ignore the branch: forks the Linux story and
  loses upstream's live-proven XR seams and AppImage distribution.
