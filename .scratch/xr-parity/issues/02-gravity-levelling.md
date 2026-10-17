# 02: Gravity levelling in questlhsync-xr

**What to build:** the SteamVR driver's hidraw Watchman ingest (`gravity.cpp`: same packet decoding, Kalman, and receiver calibration files) ported into the XR app, levelling the reference frame, with the HID capture and replay tooling from the retired stack.

**Blocked by:** 01 (Station steadiness and the stations.json anchor) — levelling applies to the averaged frame.

**Status:** done (code in; live decode proof in 05, replay proof in 04)?

- [ ] Live dongles decode with receiver calibration applied
- [ ] `replay_hid.py` reproduces the banked rest-motion-rest capture's leveling bit-for-bit
- [ ] Leveled frame persists in `stations.json` like the rest of the reference frame
