"""Replay a banked Watchman accelerometer capture through the IMU ingest seam.

Every sample flows through Gravity::ReplayHidBin (src/driver/gravity.cpp: the same DecodeWatchman fields
the live hidraw reader feeds OnImu, grouped by device-clock continuity), via
the qlhs_hid_dump bridge built from src/linux/hid_dump.cpp - nothing is
redecoded here, so live and replay can never drift apart.

  replay_hid.py <capture.bin> --config-dir DIR [--check] [--summary] [--tsv FILE]

--check asserts external behavior only (stream coherence plus the leveling
effect: rest-first vs rest-last agree near 1 g once the receiver factory
calibration applies), never filter internals. Independent truth: the
rest-motion-rest capture plus Windows gravity.json (LHR-3E17889F already near
1 g at rest). Pure stdlib: runs on a bare python3, no hardware needed.
"""
import json
import os
import statistics
import subprocess
import sys
import tempfile

G = 9.80665
CPG = 4096.0


def repo_root():
    here = os.path.abspath(__file__)
    return os.path.dirname(os.path.dirname(os.path.dirname(here)))


def fail(msg):
    sys.stderr.write("FAIL: %s\n" % msg)
    sys.exit(1)


def find_cxx():
    for c in (os.environ.get("CXX"), "c++", "g++"):
        if c and any(
            os.access(os.path.join(d, c), os.X_OK)
            for d in os.environ.get("PATH", "").split(os.pathsep)
        ):
            return c
    fail("no C++ compiler (c++/g++) to build the hid replay bridge")


def build_dump(root):
    srcs = [
        os.path.join(root, "src/linux/hid_dump.cpp"),
        os.path.join(root, "src/driver/gravity.cpp"),
        os.path.join(root, "src/driver/sync.cpp"),
    ]
    for s in srcs:
        if not os.path.isfile(s):
            fail("missing %s" % s)
    cache = os.environ.get("XDG_CACHE_HOME", os.path.join(os.path.expanduser("~"), ".cache"))
    outdir = os.path.join(cache, "qlhsync")
    os.makedirs(outdir, exist_ok=True)
    exe = os.path.join(outdir, "qlhs_hid_dump")
    if not os.path.isfile(exe) or any(
        os.path.getmtime(s) > os.path.getmtime(exe) for s in srcs
    ):
        tmp = tempfile.mktemp(dir=outdir, prefix="hid-dump-")
        r = subprocess.run(
            [find_cxx(), "-std=c++17", "-O2", "-Isrc/driver", "-o", tmp] + srcs + ["-pthread"],
            cwd=root,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        if r.returncode != 0:
            fail("hid replay bridge does not build:\n%s" % r.stdout)
        os.replace(tmp, exe)
    return exe


def load_calib(config_dir):
    try:
        names = sorted(os.listdir(config_dir))
    except OSError:
        fail("receiver calibrations missing under %s" % config_dir)
    for n in names:
        p = os.path.join(config_dir, n, "config.json")
        try:
            with open(p, encoding="utf-8") as f:
                c = json.load(f)
            imu = c["imu"]
            return list(imu["acc_bias"]), list(imu["acc_scale"]), n
        except (OSError, ValueError, KeyError, TypeError):
            continue
    fail("no receiver config with imu.acc_bias/acc_scale under %s" % config_dir)


def main(argv):
    args = [a for a in argv if not a.startswith("-")]
    opts = [a for a in argv if a.startswith("-")]
    cfgdir = None
    tsv_path = None
    for i, a in enumerate(argv):
        if a == "--config-dir" and i + 1 < len(argv):
            cfgdir = argv[i + 1]
        if a == "--tsv" and i + 1 < len(argv):
            tsv_path = argv[i + 1]
    if not args:
        sys.stderr.write(__doc__.split("\n")[8].strip() + "\n")
        sys.exit(2)
    cap = args[0]
    if not os.path.isfile(cap):
        sys.stderr.write(
            "banked hid capture missing at %s "
            "(record via src/tools/capture_hid.py, rest-motion-rest)\n" % cap
        )
        sys.exit(2)
    if cfgdir is None:
        cfgdir = os.environ.get("QLHS_LH_CONFIG_DIR", os.path.expanduser("~/downloads/lighthouse-config-backup"))
    if not os.path.isfile(os.path.join(cfgdir, "lhr-3e17889f", "config.json")):
        sys.stderr.write("receiver calibrations missing under %s\n" % cfgdir)
        sys.exit(2)

    exe = build_dump(repo_root())
    r = subprocess.run([exe, cap], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode != 0:
        fail("hid replay bridge failed:\n%s" % r.stderr)
    summary = r.stderr.strip().splitlines()[-1] if r.stderr.strip() else ""
    if tsv_path:
        with open(tsv_path, "w", encoding="utf-8") as f:
            f.write(r.stdout)

    if "--summary" in opts or "--check" in opts:
        per = {}
        last = {}
        coherent = True
        span = 0.0
        total = 0
        tails = []  # (arrival, ax, ay, az) kept for the rest-level check
        for ln in r.stdout.splitlines():
            s = ln.split()
            if len(s) != 9:
                continue
            stream, arr, tick = int(s[0]), float(s[1]), int(s[2])
            a = (int(s[3]), int(s[4]), int(s[5]))
            total += 1
            per[stream] = per.get(stream, 0) + 1
            if arr > span:
                span = arr
            if stream in last:
                d = (tick - last[stream]) & 0xFFFFFFFF
                if d == 0 or d > 2000000:
                    coherent = False
            last[stream] = tick
            tails.append((arr, a))
        print("info %s" % summary)
        print("info %d streams over %.0f s" % (len(per), span))
        if "--check" in opts:
            if not (400000 <= total <= 2200000):
                fail("insane sample count %d for the banked capture" % total)
            print("ok sane sample count through the live reader's decode path (%d)" % total)
            if len(per) != 3:
                fail("want three device-clock streams, got %d" % len(per))
            print("ok three device-clock streams (banked capture holds three IMUs)")
            for stream, n in sorted(per.items()):
                if not (100000 <= n <= 300000):
                    fail("stream %d carries %d samples (want its ~193k share)" % (stream, n))
            print("ok each stream carries its share (~193k samples)")
            if not coherent:
                fail("a stream clock runs backwards or jumps")
            print("ok each stream tick-monotonic (one coherent device clock)")
            if span <= 600:
                fail("capture spans %.0f s (want rest-motion-rest, >600 s)" % span)
            bias, scale, calname = load_calib(cfgdir)

            def med(rest):
                m = []
                for arr, a in tails:
                    if (rest == "first" and arr <= 60) or (
                        rest == "last" and arr >= span - 120
                    ):
                        cx = (a[0] * (G / CPG) - bias[0]) * scale[0]
                        cy = (a[1] * (G / CPG) - bias[1]) * scale[1]
                        cz = (a[2] * (G / CPG) - bias[2]) * scale[2]
                        m.append((cx * cx + cy * cy + cz * cz) ** 0.5)
                return statistics.median(m)

            first, lastm = med("first"), med("last")
            print("info calibrated rest |a| med first=%.3f last=%.3f m/s^2 (%s)" % (first, lastm, calname))
            if abs(first / G - 1) >= 0.05 or abs(lastm / G - 1) >= 0.05:
                fail("rest tails read %.3f/%.3f m/s^2 (want 1 g once %s applies)" % (first, lastm, calname))
            print("ok rest tails read 1 g (receiver calibration applied)")
            if abs(first - lastm) >= 0.1:
                fail("rest-first vs rest-last disagree (%.3f vs %.3f)" % (first, lastm))
            print("ok rest-first vs rest-last level agrees (reference frame settles level)")
            print("RESULT ok")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
