# 04: Hardware-free harness

**What to build:** the replay loop — recorded sightings and poses plus accelerometer capture — runnable end to end against the app's solver with zero hardware, so steadiness and leveling are verifiable in CI.

**Blocked by:** 01 (Station steadiness), 02 (Gravity levelling).

**Status:** in-progress — the steadiness check is green (`nix build .#checks.x86_64-linux.steadiness`); the gravity offline tester needs upstream's `gravity.cpp` decode/calibration exposed as test seams first.

- [x] Steadiness asserted at the readings-out boundary: an outlier absorbed, a repeated one moves (src/xr/steadiness.h via src/tools/steadiness_test.cpp)
- [ ] Harness asserts lock convergence and leveling — pending the gravity seam port from the retired stack
- [x] Ported tooling runs from the new tree (`capture_hid.py`, `replay_hid.py`, `pull_calib.py`; `replay.cpp` is already upstream's)
- [ ] Fixture list documents every banked recording and its calibration companion
