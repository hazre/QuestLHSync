"""Capture Watchman dongle HID reports with host timestamps for sim replay.

Format per record: <mono_ns u64 LE><len u16 LE><raw report bytes>.
Matches gravity.cpp ReadLoop: reports 0x23 (1 packet), 0x24 (2, second at +30).
Run: sudo python3 tools/capture_hid.py --out hid-<serial>-<date>.bin [/dev/hidrawX ...]
Ctrl-C stops. Also copy lighthouse/<serial>/config.json alongside.
"""
import os
import struct
import sys
import time

VID = "28de"


def find_watchman():
    out = []
    base = "/sys/class/hidraw"
    if not os.path.isdir(base):
        return out
    for h in sorted(os.listdir(base)):
        ue = os.path.join(base, h, "device", "uevent")
        try:
            txt = open(ue, errors="replace").read()
        except OSError:
            continue
        if VID in txt.lower():
            out.append("/dev/" + h)
    return out


def main():
    args = sys.argv[1:]
    devs = [a for a in args if a.startswith("/dev/hidraw")]
    outp = None
    for i, a in enumerate(args):
        if a == "--out" and i + 1 < len(args):
            outp = args[i + 1]
    if not devs:
        devs = find_watchman()
    if not devs:
        sys.exit("no vid_28de hidraw found; pass /dev/hidrawX explicitly")
    if outp is None:
        outp = "hid-%d.bin" % int(time.time())
    print("recording %s -> %s (Ctrl-C stops)" % (",".join(devs), outp))
    fds = [os.open(d, os.O_RDONLY | os.O_NONBLOCK) for d in devs]
    import select

    n = 0
    with open(outp, "wb") as f:
        try:
            while True:
                r, _, _ = select.select(fds, [], [], 0.5)
                for fd in r:
                    try:
                        buf = os.read(fd, 512)
                    except OSError:
                        continue
                    if len(buf) < 2 or buf[0] not in (0x23, 0x24):
                        continue
                    mono = time.clock_gettime_ns(time.CLOCK_MONOTONIC)
                    f.write(struct.pack("<QH", mono, len(buf)) + buf)
                    n += 1
                    if n % 500 == 0:
                        print("%d reports..." % n, flush=True)
        except KeyboardInterrupt:
            pass
    print("wrote %d reports to %s" % (n, outp))


if __name__ == "__main__":
    main()
