"""One-shot camera-calibration pull from headset lhsyncd (frozen protocol).

Connects TCP, reads server-first H line, then 'C <len> <name>' + len raw JSON
bytes, saves them. Closes immediately. Read-only against the daemon.

This is how ~/downloads/qlhs-20261006-164625.calib.json was obtained
(ticket 03): every session recording needs its calibration companion
(spec Further Notes), and logs never contain the C bytes.

Usage: python3 pull_calib.py [host] [port] > calib.json
  e.g. python3 pull_calib.py 192.168.178.70 47280 > qlhs-SESSION.calib.json
"""
import socket
import sys

HOST = sys.argv[1] if len(sys.argv) > 1 else "192.168.178.70"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 47280


def main():
    s = socket.create_connection((HOST, PORT), timeout=10)
    s.settimeout(10)
    buf = b""
    calib_name = None
    need = 0
    h_line = None
    try:
        while True:
            chunk = s.recv(65536)
            if not chunk:
                break
            buf += chunk
            while True:
                if need:
                    if len(buf) < need:
                        break
                    payload = buf[:need]
                    sys.stdout.write(payload.decode("utf-8"))
                    sys.stdout.flush()
                    print(f"\n# saved C {calib_name} {len(payload)} bytes",
                          file=sys.stderr)
                    return 0
                e = buf.find(b"\n")
                if e < 0:
                    break
                line = buf[:e].rstrip(b"\r").decode("utf-8", "replace")
                buf = buf[e + 1:]
                if not line or len(line) < 2 or line[1] != " ":
                    continue
                if line[0] == "H" and h_line is None:
                    h_line = line
                    print(f"# H: {line[:160]}", file=sys.stderr)
                elif line[0] == "C":
                    parts = line.split()
                    need = int(parts[1])
                    calib_name = parts[2] if len(parts) > 2 else "?"
                    print(f"# C: need={need} name={calib_name}",
                          file=sys.stderr)
                    if not (0 < need < (64 << 20)):
                        print("# bad len", file=sys.stderr)
                        return 2
    finally:
        s.close()
    print("# stream ended before calibration arrived", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
