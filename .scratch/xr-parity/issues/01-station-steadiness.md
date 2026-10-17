# 01: Station steadiness and the stations.json anchor

**What to build:** `questlhsync-xr` averaging successive `lighthousedb.json` readings of base-station placement with the SteamVR driver's semantics — absorb one outlier, treat a repeated outlier as a moved station and rebuild — and persisting the averaged frame in `stations.json` so alignment starts fast with SteamVR closed.

**Blocked by:** None.

**Status:** done (code in; the outlier/move test comes with 04's harness)

- [ ] An outlier reading is absorbed; a repeated one moves the frame
- [ ] `stations.json` is written and reloaded across app restarts
- [ ] With SteamVR closed, alignment starts from the anchor without re-averaging
