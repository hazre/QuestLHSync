// Station steadiness (the driver's Relations semantics, per station): a reading up to 15 cm / 2.5 deg from the
// average is absorbed; a second one within 6 cm / 1.0 deg of the first means the station moved. SteamVR rewrites
// lighthousedb.json as it re-places stations and each start-up rewrite can sit centimetres from the last, so every
// reading fed as it is moves the reference frame under the players. The solver only hears the layer's answer.
#pragma once
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../driver/mathx.h"

// the driver's log lines' formatter (relations.cpp has its own: this file can't depend on the app)
inline std::string SFmt(const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  return buf;
}

constexpr double kFarM = 0.15, kFarDeg = 2.5;
constexpr double kAgreeM = 0.06, kAgreeDeg = 1.0;
constexpr size_t kKeepPlace = 30;

struct Place {
  V3 p;
  Quat q;
};

inline Place ToPlace(const std::pair<V3, M3> &s) { return {s.first, ToQuat(s.second)}; }

inline std::pair<V3, M3> ToStation(const Place &p) { return {p.p, ToM3(p.q)}; }

inline Place MeanPlace(const std::vector<Place> &v) {
  Quat s{0, 0, 0, 0};
  V3 t{};
  for (auto &p : v) {
    double k = p.q.w * v[0].q.w + p.q.x * v[0].q.x + p.q.y * v[0].q.y + p.q.z * v[0].q.z < 0 ? -1 : 1;  // q and -q are the same turn
    s = {s.w + k * p.q.w, s.x + k * p.q.x, s.y + k * p.q.y, s.z + k * p.q.z};
    t = t + p.p;
  }
  double n = std::sqrt(s.w * s.w + s.x * s.x + s.y * s.y + s.z * s.z);
  return {t * (1.0 / v.size()), {s.w / n, s.x / n, s.y / n, s.z / n}};
}

inline bool PlaceFar(const Place &a, const Place &b, double m, double deg) {
  return norm(a.p - b.p) > m || QuatDeg(a.q, b.q) > deg;
}

struct Steady {
  // Applies one reading of a station. Returns the place the solver should believe: the running average, or the new
  // one once a move is proven. say gets what the reading did, one line per reading.
  std::pair<V3, M3> Apply(const std::string &serial, const std::pair<V3, M3> &s, std::string &say) {
    Place p = ToPlace(s);
    auto &v = hist_[serial];
    if (v.empty()) {
      v.push_back(p);
      say = "first reading, kept for averaging";
      return ToStation(p);
    }
    Place m = MeanPlace(v);
    double cm = norm(p.p - m.p) * 100, d = QuatDeg(p.q, m.q);
    auto pend = pend_.find(serial);
    if (!PlaceFar(p, m, kFarM, kFarDeg)) {
      v.push_back(p);
      if (v.size() > kKeepPlace) v.erase(v.begin());
      if (pend != pend_.end()) pend_.erase(pend);  // a good reading cancels a pending outlier
      say = SFmt("%.1f cm, %.2f deg from the average of %zu: kept the average", cm, d, v.size());
      return ToStation(m);
    }
    if (pend != pend_.end() && !PlaceFar(p, pend->second, kAgreeM, kAgreeDeg)) {
      v = {pend->second, p};
      pend_.erase(pend);
      say = SFmt("%.1f cm, %.2f deg from the average twice: moved, averaging from the new place", cm, d);
      return ToStation(MeanPlace(v));
    }
    pend_[serial] = p;
    say = SFmt("%.1f cm, %.2f deg from the average of %zu: kept the average (another like it means a station moved)",
              cm, d, v.size());
    return ToStation(m);
  }

  void Forget(const std::string &serial) { hist_.erase(serial), pend_.erase(serial); }

 private:
  std::map<std::string, std::vector<Place>> hist_;
  std::map<std::string, Place> pend_;
};
