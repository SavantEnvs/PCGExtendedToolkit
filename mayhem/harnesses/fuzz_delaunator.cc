// delaunator::Delaunator (Source/ThirdParty/Delaunator, PCGEx-patched) as PCGExCore's
// TDelaunay2::ProcessDelaunator drives it: a flat x,y coordinate vector, construction, then a
// walk of triangles/halfedges/hull that relies on the documented index invariants.
#include <cmath>
#include <cstdlib>
#include <fuzzer/FuzzedDataProvider.h>
#include <vector>

#include "ThirdParty/Delaunator/include/delaunator.hpp"

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  // ProcessDelaunator does the same one-time init of the exact predicates.
  UE::Geometry::ExactPredicates::GlobalInit();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  const uint8_t mode = fdp.ConsumeIntegral<uint8_t>();
  std::vector<double> coords;
  while (fdp.remaining_bytes() > 0 && coords.size() < 2 * 2048) {
    double v;
    switch (mode % 3) {
      case 0: v = fdp.ConsumeIntegralInRange<int>(-8, 8); break;          // dense lattice
      case 1: v = fdp.ConsumeIntegral<int16_t>() * 0.25; break;           // grid
      default:
        // UE world coordinates: bounded by UE_LARGE_WORLD_MAX (2^43).
        v = fdp.ConsumeFloatingPointInRange<double>(-8796093022208.0, 8796093022208.0);
        break;
    }
    coords.push_back(v);
  }
  if (coords.size() & 1) coords.pop_back();
  // PCGEx's TDelaunay2::Process returns early for <= 2 positions before calling Delaunator.
  if (coords.size() < 6) return -1;

  delaunator::Delaunator d(coords);
  if (d.runtime_error) return 0;
  const size_t n = coords.size() / 2;
  const size_t nh = d.triangles.size();
  if (d.halfedges.size() != nh || nh % 3 != 0) abort();
  for (size_t e = 0; e < nh; ++e) {
    if (d.triangles[e] >= n) abort();
    const size_t o = d.halfedges[e];
    if (o != delaunator::INVALID_INDEX && (o >= nh || d.halfedges[o] != e)) abort();
  }
  (void)d.get_hull_area();
  return 0;
}
