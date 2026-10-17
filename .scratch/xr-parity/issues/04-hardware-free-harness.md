# 04: Hardware-free harness

**What to build:** the replay loop — recorded sightings and poses plus accelerometer capture — runnable end to end against the app's solver with zero hardware, so steadiness and leveling are verifiable in CI.

**Blocked by:** 01 (Station steadiness), 02 (Gravity levelling).

**Status:** ready-for-agent

- [ ] Harness asserts lock convergence, frame steadiness, and leveling — not internals
- [ ] Ported tooling (`capture_hid.py`, `replay_hid.py`, `pull_calib.py`) runs from the new tree
- [ ] Fixture list documents every banked recording and its calibration companion
