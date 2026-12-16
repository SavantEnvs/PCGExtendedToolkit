// ClipperOffset (clipper.offset.cpp, incl. the PCGEx DoGroupOffset fix) as PCGEx's offset and
// inflate nodes use it: several path groups with their own join/end types, a fixed delta or a
// per-vertex DeltaCallback64, executed to Paths64 and PolyTree64.
#include <cmath>

#include "fuzz_common.h"

using namespace pcgexfuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  const uint8_t flags = fdp.ConsumeIntegral<uint8_t>();
  const uint8_t mode = fdp.ConsumeIntegral<uint8_t>();
  const double miter = fdp.ConsumeFloatingPointInRange<double>(1.0, 100.0);
  const double arc_tol = fdp.ConsumeFloatingPointInRange<double>(0.0, 1000.0);
  const double delta = fdp.ConsumeFloatingPointInRange<double>(-10000.0, 10000.0);
  const double cb_scale = fdp.ConsumeFloatingPointInRange<double>(-10.0, 10.0);

  ClipperOffset co(miter, arc_tol, flags & 1, flags & 2);
  if (flags & 4) co.SetZCallback(BlendZ);
  size_t budget = 768;
  const size_t n_groups = fdp.ConsumeIntegralInRange<size_t>(1, 4);
  for (size_t g = 0; g < n_groups && fdp.remaining_bytes() > 0; ++g) {
    const JoinType jt = static_cast<JoinType>(fdp.ConsumeIntegralInRange<int>(0, 3));
    const EndType et = static_cast<EndType>(fdp.ConsumeIntegralInRange<int>(0, 4));
    co.AddPaths(ReadPaths(fdp, mode, static_cast<uint32_t>(g * 100), budget), jt, et);
  }

  if (flags & 8) {
    Paths64 out;
    co.Execute(
        [cb_scale, delta](const Path64& path, const PathD&, size_t curr, size_t) {
          return delta * 0.001 + cb_scale * static_cast<double>(curr % 7) +
                 static_cast<double>(path.size() % 5);
        },
        out);
  } else if (flags & 16) {
    PolyTree64 tree;
    co.Execute(delta, tree);
  } else {
    Paths64 out;
    co.Execute(delta, out);
  }
  return 0;
}
