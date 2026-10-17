// A steadiness test for test_station_steadiness.sh: asserts what the driver's relations.cpp semantics promise — an
// outlier is absorbed, a repeated outlier moves the frame.
#include <cmath>
#include <cstdio>
#include <string>

#include "xr/steadiness.h"

static int fails = 0;

static void Check(bool ok, const char *what) {
  printf("%s %s\n", ok ? "ok" : "FAIL", what);
  if (!ok) fails++;
}

static std::pair<V3, M3> Pose(double x, double y, double z) { return {V3{x, y, z}, M3{}}; }

int main() {
  Steady st;
  std::string say;

  st.Apply("LHB-A", Pose(2, 1, 3), say);
  st.Apply("LHB-A", Pose(2.01, 1.005, 3.01), say);  // 1.5 cm: absorbed
  Check(norm(st.Apply("LHB-A", Pose(2.02, 1.01, 3.02), say).first - V3{2, 1, 3}) < 0.01,
        "steadiness: readings near the average keep the average");

  // one odd reading: absorbed, the frame doesn't move
  st.Apply("LHB-A", Pose(0.5, 0.5, 0.5), say);
  Check(say.find("kept the average") != std::string::npos,
        "steadiness: one odd reading is absorbed ('kept the average')");
  Check(norm(st.Apply("LHB-A", Pose(2.02, 1.01, 3.02), say).first - V3{2, 1, 3}) < 0.02,
        "steadiness: after the odd reading the frame is still where it was");

  // a second odd reading near the first: the station moved
  st.Apply("LHB-A", Pose(0.5, 0.5, 0.5), say);
  Check(say.find("moved") != std::string::npos, "steadiness: a repeated odd reading moves");

  // after the move, the new place is the one kept
  V3 now = st.Apply("LHB-A", Pose(0.5, 0.5, 0.5), say).first;
  Check(norm(now - V3{0.5, 0.5, 0.5}) < 0.1, "steadiness: the new place is the one kept");

  return fails ? 1 : 0;
}
