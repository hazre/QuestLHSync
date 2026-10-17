// Offline gravity harness, over the same seams the live hidraw reader uses.
// Seams under test (spec Testing Decisions, the readings-in/stations-out boundary):
//   1. Gravity::DecodeWatchman - the Watchman report decode (0x23 one packet,
//      0x24 two with the second at +30, Watchman v2 0x80 IMU first) shared by the
//      live hidraw reader and this offline check, so both read identically.
//   2. Gravity::OnImu - the IMU ingest entry the live reader and the
//      replayer share (gravity.cpp path, Sync::GravityFrame/SetGravity downstream).
//   3. Gravity::ParseCalibJson - the device calibration
//      (lighthouse/<serial>/config.json acc_bias/scale + head/imu axes).
//   4. Gravity::ReplayHidBin - a recorded capture through the shared decode
//      and stream grouping (capture_hid.py framing).
// Banked fixture: a capture in capture_hid.py framing with rest-motion-rest
// phases (43 MB class, three IMU streams), plus SteamVR's lighthouse config
// backup beside it. Paths via QLHS_HID_BIN and QLHS_LH_CONFIG_DIR (the
// hardware-free harness: no hardware here, only the banked fixtures). With no
// fixture present this exits ok after printing "skip" lines - the fixtures are
// re-banked on hardware with capture_hid.py (docs/fixtures.md).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "driver/gravity.h"
#include "driver/sync.h"

namespace {

int failures = 0;

void Check(bool ok, const char *name) {
  printf("%s %s\n", ok ? "ok" : "FAIL", name);
  if (!ok) failures++;
}

void Skip(const std::string &why) {
  printf("skip %s\n", why.c_str());
}

std::string EnvOr(const char *k, const std::string &def) {
  const char *v = getenv(k);
  return v && *v ? v : def;
}
std::string Home() {
  const char *h = getenv("HOME");
  return h ? h : ".";
}

struct Sample {
  uint64_t mono;
  uint32_t tick;
  double ax, ay, az, gx, gy, gz;
};

bool ReadBin(const std::string &path, std::vector<Sample> &out, long &nrec, uint64_t &t0) {
  FILE *f = fopen(path.c_str(), "rb");
  if (!f) return false;
  nrec = 0;
  t0 = 0;
  bool have_t0 = false;
  unsigned char hdr[10];
  while (fread(hdr, 1, 10, f) == 10) {
    uint64_t mono;
    uint16_t len;
    memcpy(&mono, hdr, 8);
    memcpy(&len, hdr + 8, 2);
    std::vector<unsigned char> buf(len);
    if (len == 0 || fread(buf.data(), 1, len, f) != len) break;
    if (!have_t0) {
      t0 = mono;
      have_t0 = true;
    }
    nrec++;
    uint32_t ticks[2];
    int16_t v[2][6];
    int n = Gravity::DecodeWatchman(buf.data(), buf.size(), ticks, v);
    for (int i = 0; i < n; i++)
      out.push_back({mono, ticks[i], (double)v[i][0], (double)v[i][1], (double)v[i][2], (double)v[i][3],
                     (double)v[i][4], (double)v[i][5]});
  }
  fclose(f);
  return true;
}

double Med(std::vector<double> v) {
  if (v.empty()) return 0;
  size_t m = v.size() / 2;
  std::nth_element(v.begin(), v.begin() + (long)m, v.end());
  return v[m];
}
double Pctl(std::vector<double> v, double q) {
  if (v.empty()) return 0;
  size_t k = (size_t)(q * (v.size() - 1));
  std::nth_element(v.begin(), v.begin() + (long)k, v.end());
  return v[k];
}

struct WinStat {
  double acc_med, acc_spread, gyro_med, gyro_p95;
};

WinStat StatWindow(const std::vector<Sample> &s) {
  std::vector<double> am, gm;
  am.reserve(s.size());
  gm.reserve(s.size());
  for (auto &e : s) {
    am.push_back(std::sqrt(e.ax * e.ax + e.ay * e.ay + e.az * e.az));
    gm.push_back(std::sqrt(e.gx * e.gx + e.gy * e.gy + e.gz * e.gz));
  }
  return {Med(am), Pctl(am, 0.95) - Pctl(am, 0.05), Med(gm), Pctl(gm, 0.95)};
}

std::string ReadText(const std::string &path) {
  FILE *f = fopen(path.c_str(), "rb");
  if (!f) return "";
  std::string out;
  char b[1 << 16];
  size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) out.append(b, n);
  fclose(f);
  return out;
}

}  // namespace

int main() {
  std::string bin = EnvOr("QLHS_HID_BIN", Home() + "/downloads/hid-rest-motion-rest.bin");
  std::string cfgdir = EnvOr("QLHS_LH_CONFIG_DIR", Home() + "/downloads/lighthouse-config-backup");

  std::vector<Sample> all;
  long nrec = 0;
  uint64_t file_t0 = 0;
  bool opened = ReadBin(bin, all, nrec, file_t0);
  if (!opened || all.empty()) {
    Check(true, "harness: compiles, decodes nothing without hardware");
    Skip("banked capture " + bin + " not present: re-bank with capture_hid.py (docs/fixtures.md, ticket 05)");
    printf("RESULT ok (fixtures absent)\n");
    return 0;
  }
  Check(opened, "banked hid bin opens and decodes through DecodeWatchman");
  printf("info %ld records -> %zu imu samples\n", nrec, all.size());

  Check(all.size() >= 400000 && all.size() <= 2200000, "decode: sane imu sample count for 43 MB banked capture");

  double t0 = all.front().mono / 1e9, t1 = all.back().mono / 1e9;
  Check(t1 - t0 > 600, "decode: capture spans rest-motion-rest (>600 s)");
  const double W = 30.0;
  int nw = (int)((t1 - t0) / W) + 1;
  std::vector<std::vector<Sample>> wins(nw);
  for (auto &e : all) {
    int k = (int)((e.mono / 1e9 - t0) / W);
    if (k >= 0 && k < nw) wins[k].push_back(e);
  }
  auto stat = [&](double from, double to) {
    std::vector<Sample> m;
    for (int k = 0; k < nw; k++)
      if (k * W + W / 2 >= from && k * W + W / 2 <= to) m.insert(m.end(), wins[k].begin(), wins[k].end());
    return StatWindow(m);
  };

  WinStat restA = stat(0, 60), restB = stat(t1 - t0 - 120, t1 - t0);
  printf("info rest-first 60 s: |a| med %.0f spread %.0f gyro med %.0f\n", restA.acc_med, restA.acc_spread,
         restA.gyro_med);
  printf("info rest-last 120 s: |a| med %.0f spread %.0f gyro med %.0f\n", restB.acc_med, restB.acc_spread,
         restB.gyro_med);
  for (const char *tag : {"rest-first", "rest-last"}) {
    WinStat r = tag[5] == 'f' ? restA : restB;
    std::string t = tag;
    Check(r.gyro_med < 100, (t + ": rest gyro quiet (level)").c_str());
    Check(r.acc_med > 3900 && r.acc_med < 4400, (t + ": rest |a| near 1 g").c_str());
    Check(r.acc_spread < 400, (t + ": rest |a| tight (level)").c_str());
  }

  bool motion = false;
  for (int k = 0; k < nw; k++) {
    double mid = k * W + W / 2;
    if (mid < 60 || mid > t1 - t0 - 120 || wins[k].size() < 1000) continue;
    WinStat w = StatWindow(wins[k]);
    if (w.gyro_p95 > 1500 && w.acc_spread > 200) {
      motion = true;
      printf("info motion window +%.0fs: gyro p95 %.0f |a| spread %.0f\n", mid, w.gyro_p95, w.acc_spread);
      break;
    }
  }
  Check(motion, "motion: a middle window deviates (gyro energy + |a| spread)");

  Gravity::ImuCalib cal;
  Check(Gravity::ParseCalibJson(ReadText(cfgdir + "/lhr-3e17889f/config.json"), cal),
        "calib: VIVE Tracker 3.0 device config parses");
  bool sane = true;
  for (int i = 0; i < 3; i++) sane &= std::fabs(cal.bias[i]) < 0.2 && cal.scale[i] > 0.95 && cal.scale[i] < 1.05;
  Check(sane, "calib: factory bias/scale sane (offsets under 0.2 m/s^2)");
  {
    const double kG = 9.80665, cpg = 4096.0;
    Check(restB.acc_med > 0.9 * cpg && restB.acc_med < 1.1 * cpg,
          "calib: rest |a| picks the 4096 counts-per-g class");
    // Per-sample calibrated magnitude: orientation-independent, so multi-device
    // banked captures still read 1 g at rest once the calibration applies.
    std::vector<Sample> m;
    for (int k = 0; k < nw; k++)
      if (k * W + W / 2 >= t1 - t0 - 120) m.insert(m.end(), wins[k].begin(), wins[k].end());
    std::vector<double> calm;
    calm.reserve(m.size());
    for (auto &e : m) {
      double cx = (e.ax * (kG / cpg) - cal.bias[0]) * cal.scale[0];
      double cy = (e.ay * (kG / cpg) - cal.bias[1]) * cal.scale[1];
      double cz = (e.az * (kG / cpg) - cal.bias[2]) * cal.scale[2];
      calm.push_back(std::sqrt(cx * cx + cy * cy + cz * cz));
    }
    double g = Med(calm);
    printf("info calibrated rest |a| med %.3f m/s^2 over %zu samples\n", g, calm.size());
    Check(std::fabs(g / kG - 1) < 0.05, "calib: calibrated rest reads 1 g (device calibration applied)");
  }
  {
    int missing = 0;
    for (const char *d : {"lhr-54ef52ba", "lhr-73ed2469", "lhr-bc596a78"})
      if (!Gravity::ParseCalibJson(ReadText(std::string(cfgdir) + "/" + d + "/config.json"), cal)) missing++;
    Check(missing == 3, "calib: devices without factory bias/scale stay unused, never crash");
  }

  {
    char tmp[] = "/tmp/qlhs-grav-test-XXXXXX";
    Check(mkdtemp(tmp) != nullptr, "ingest: temp state dir");
    Gravity grav(tmp, [](const std::string &) {}, false);
    grav.SetConfigDir(cfgdir);
    grav.SetDevice(3, "LHR-3E17889F", "test-receiver");
    double base = all[0].mono / 1e9;
    size_t stride = all.size() / 3000 + 1;
    for (size_t i = 0; i < all.size(); i += stride) {
      int16_t a[3] = {(int16_t)all[i].ax, (int16_t)all[i].ay, (int16_t)all[i].az};
      int16_t g[3] = {(int16_t)all[i].gx, (int16_t)all[i].gy, (int16_t)all[i].gz};
      grav.OnImu("test-receiver", all[i].mono / 1e9 - base, (uint32_t)(i * 2137), a, g);
    }
    grav.Process(5.0);
    Check(true, "ingest: banked samples flow through OnImu/Process without crash");
  }

  // The replay path is Gravity::ReplayHidBin over the same file; the side below decodes per record like the live
  // ReadLoop. Assert identical decoded+calibrated sample streams, streams grouped by device-clock continuity.
  {
    struct RS {
      int stream;
      double arr;
      uint32_t tick;
      int16_t a[3], g[3];
    };
    std::vector<RS> replayed;
    bool rrok = Gravity::ReplayHidBin(bin, [&](int stream, double arr, uint32_t tick, const int16_t a[3],
                                               const int16_t gg[3]) {
      RS r;
      r.stream = stream;
      r.arr = arr;
      r.tick = tick;
      memcpy(r.a, a, sizeof r.a);
      memcpy(r.g, gg, sizeof r.g);
      replayed.push_back(r);
    });
    Check(rrok, "replay: banked bin replays through the shared decode");
    Check(replayed.size() == all.size(), "replay: same sample count as the live decode path");
    std::map<int, long> per;
    for (auto &r : replayed) per[r.stream]++;
    Check(per.size() == 3, "replay: three device-clock streams (banked capture holds three IMUs)");
    bool share = true;
    for (auto &kv : per)
      if (kv.second < 100000 || kv.second > 300000) share = false;
    Check(share, "replay: each stream carries its share (~193k samples)");
    std::map<int, uint32_t> last;
    bool coherent = true;
    for (auto &r : replayed) {
      auto it = last.find(r.stream);
      if (it != last.end()) {
        uint32_t d = r.tick - it->second;
        if (d == 0 || d > 2000000) coherent = false;
      }
      last[r.stream] = r.tick;
    }
    Check(coherent, "replay: each stream tick-monotonic (one coherent device clock)");
    bool same = replayed.size() == all.size();
    if (same) {
      for (size_t i = 0; i < all.size(); i++) {
        double arr = (all[i].mono - file_t0) / 1e9;
        if (replayed[i].arr != arr || replayed[i].tick != all[i].tick ||
            replayed[i].a[0] != (int16_t)all[i].ax || replayed[i].a[1] != (int16_t)all[i].ay ||
            replayed[i].a[2] != (int16_t)all[i].az || replayed[i].g[0] != (int16_t)all[i].gx ||
            replayed[i].g[1] != (int16_t)all[i].gy || replayed[i].g[2] != (int16_t)all[i].gz) {
          same = false;
          break;
        }
      }
    }
    Check(same, "replay: live-path vs replay-path streams identical bit-for-bit over the banked bin");
    {
      Gravity::ImuCalib cal2;
      bool pok = Gravity::ParseCalibJson(ReadText(cfgdir + "/lhr-3e17889f/config.json"), cal2);
      const double kG = 9.80665, cpg = 4096.0;
      auto calmed = [&](bool use_replay) {
        std::vector<double> m;
        double span = (all.back().mono - file_t0) / 1e9;
        for (size_t i = 0; i < all.size(); i++) {
          double t = (use_replay ? replayed[i].arr : (all[i].mono - file_t0) / 1e9);
          if (t < span - 120) continue;
          double ax = use_replay ? replayed[i].a[0] : all[i].ax;
          double ay = use_replay ? replayed[i].a[1] : all[i].ay;
          double az = use_replay ? replayed[i].a[2] : all[i].az;
          double cx = (ax * (kG / cpg) - cal2.bias.x) * cal2.scale.x;
          double cy = (ay * (kG / cpg) - cal2.bias.y) * cal2.scale.y;
          double cz = (az * (kG / cpg) - cal2.bias.z) * cal2.scale.z;
          m.push_back(std::sqrt(cx * cx + cy * cy + cz * cz));
        }
        return Med(m);
      };
      double live_g = pok ? calmed(false) : 0, replay_g = pok ? calmed(true) : 0;
      Check(pok && std::fabs(live_g / kG - 1) < 0.05 && std::fabs(replay_g / kG - 1) < 0.05 &&
                std::fabs(live_g - replay_g) < 1e-9,
            "replay: calibrated rest reads the same 1 g through both paths");
    }
  }

  // Rest-motion-rest phases visibly level the reference frame: replay the most rest-stable stream (minimal
  // rest-first vs rest-last head-frame direction change under the calibration) with static identity poses. Rest
  // windows must level consistently while motion windows deviate; the fit lines are the leveling output, and
  // Sync::GravityFrame stays false with no reference frame.
  {
    {
      char sdir[] = "/tmp/qlhs-grav-sync-XXXXXX";
      Check(mkdtemp(sdir) != nullptr, "level: temp sync dir");
      SyncConfig sc;
      sc.dir = sdir;
      Sync sync(sc, [](const std::string &) {});
      M3 C, turn;
      std::string key;
      Check(!sync.GravityFrame(C, turn, key), "level: no GravityFrame without a reference frame");
    }
    char gdir[] = "/tmp/qlhs-grav-level-XXXXXX";
    Check(mkdtemp(gdir) != nullptr, "level: temp gravity dir");
    std::string cfg = std::string(gdir) + "/cfg";
    std::error_code ec;
    std::filesystem::create_directories(cfg + "/lighthouse/lhr-3e17889f", ec);
    std::filesystem::copy_file(cfgdir + "/lhr-3e17889f/config.json", cfg + "/lighthouse/lhr-3e17889f/config.json", ec);
    Check(!ec, "level: lay out SteamVR device calibration");
    Gravity::ImuCalib cal3;
    Check(Gravity::ParseCalibJson(ReadText(cfgdir + "/lhr-3e17889f/config.json"), cal3),
          "level: device calibration for the leveling run");
    const double kG = 9.80665, cpg = 4096.0;
    double span = (all.back().mono - file_t0) / 1e9;
    std::map<int, int> streams;
    struct LE {
      int stream;
      double arr;
      uint32_t tick;
      int16_t a[3], g[3];
    };
    std::vector<LE> ev;
    Check(Gravity::ReplayHidBin(bin, [&](int s, double arr, uint32_t tick, const int16_t a[3], const int16_t gg[3]) {
            LE e;
            e.stream = s;
            e.arr = arr;
            e.tick = tick;
            memcpy(e.a, a, sizeof e.a);
            memcpy(e.g, gg, sizeof e.g);
            ev.push_back(e);
          }),
          "level: replay feed for the leveling run");
    for (auto &e : ev) streams[e.stream]++;
    auto headmean = [&](int s, double h0, double h1) {
      double sx = 0, sy = 0, sz = 0;
      long n = 0;
      for (auto &e : ev) {
        if (e.stream != s || e.arr < h0 || e.arr > h1) continue;
        double ax = (e.a[0] * (kG / cpg) - cal3.bias.x) * cal3.scale.x;
        double ay = (e.a[1] * (kG / cpg) - cal3.bias.y) * cal3.scale.y;
        double az = (e.a[2] * (kG / cpg) - cal3.bias.z) * cal3.scale.z;
        V3 h = cal3.head_imu * V3{ax, ay, az};
        sx += h.x;
        sy += h.y;
        sz += h.z;
        n++;
      }
      return V3{sx / n, sy / n, sz / n};
    };
    int pick = -1;
    double best = 1e9;
    for (auto &kv : streams) {
      V3 a = headmean(kv.first, 0, 60), b = headmean(kv.first, span - 120, span);
      double dot = (a.x * b.x + a.y * b.y + a.z * b.z) / norm(a) / norm(b);
      double ang = std::acos(std::max(-1.0, std::min(1.0, dot)));
      if (ang < best) {
        best = ang;
        pick = kv.first;
      }
    }
    Check(pick >= 0 && best < 10.0 / 57.2958, "level: a rest-stable stream to level by");
    std::vector<LE> one;
    for (auto &e : ev)
      if (e.stream == pick) one.push_back(e);
    std::vector<std::pair<double, std::string>> rec;
    Gravity grav(gdir, [](const std::string &) {}, false);
    grav.SetRecord([&](double t, const std::string &l) { rec.push_back({t, l}); });
    grav.SetConfigDir(cfg);
    grav.SetDevice(3, "LHR-3E17889F", "rx0");
    Gravity::Ref ref;
    ref.ok = true;
    ref.C = M3();
    ref.turn = M3();
    ref.key = "level-test";
    size_t ei = 0;
    double next_pose = 0;
    for (double now = 0; now <= span + 1; now += 1.0) {
      while (ei < one.size() && one[ei].arr <= now) {
        grav.OnImu("rx0", one[ei].arr, one[ei].tick, one[ei].a, one[ei].g);
        ei++;
      }
      while (next_pose <= now) {
        grav.OnPose(3, next_pose, {0, 0, 0}, Quat());
        next_pose += 0.01;
      }
      bool on = false;
      M3 tilt;
      grav.Step(ref, on, tilt);
      grav.Process(now);
    }
    long w_rest0 = 0, w_mid = 0, w_rest1 = 0;
    double first_tx = 0, first_tz = 0, last_tx = 0, last_tz = 0, first_g = 0, last_g = 0;
    int nf = 0;
    for (auto &pr : rec) {
      if (pr.second.rfind("W ", 0) == 0) {
        if (pr.first < 60)
          w_rest0++;
        else if (pr.first > span - 120)
          w_rest1++;
        else
          w_mid++;
      } else if (pr.second.rfind("I ", 0) == 0) {
        double tx, tz, sd, gg;
        int devs, state;
        if (sscanf(pr.second.c_str(), "I gravity %lf %lf %lf %lf %d %d", &tx, &tz, &sd, &gg, &devs, &state) == 6) {
          if (!nf) {
            first_tx = tx;
            first_tz = tz;
            first_g = gg;
          }
          last_tx = tx;
          last_tz = tz;
          last_g = gg;
          nf++;
        }
      }
    }
    printf("info level: W rest0=%ld mid=%ld rest1=%ld fits=%d\n", w_rest0, w_mid, w_rest1, nf);
    printf("info level: tilt first=%.2f last=%.2f deg g %.3f->%.3f\n", std::hypot(first_tx, first_tz),
           std::hypot(last_tx, last_tz), first_g, last_g);
    Check(w_rest0 >= 50 && w_rest1 >= 90, "level: rest phases settle (windows level each second)");
    double rest_rate = (w_rest0 + w_rest1) / 180.0, mid_rate = w_mid / (span - 180.0);
    Check(mid_rate < rest_rate, "level: motion deviates (fewer windows per second mid-capture)");
    Check(nf >= 5, "level: leveling fits recorded through the replay");
    Check(std::hypot(first_tx - last_tx, first_tz - last_tz) < 2.0,
          "level: rest-first vs rest-last level agrees (reference frame settles level)");
    Check(std::fabs(first_g / kG - 1) < 0.02 && std::fabs(last_g / kG - 1) < 0.02 &&
              std::fabs(first_g - last_g) < 0.1,
          "level: gravity magnitude stable near g");
  }

  printf(failures ? "RESULT FAIL %d\n" : "RESULT ok\n", failures);
  return failures ? 1 : 0;
}
