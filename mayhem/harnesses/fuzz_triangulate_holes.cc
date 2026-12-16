// TriangulateWithHoles (clipper.triangulation.cpp, PCGEx-maintained), called as
// PCGExClipper2Decomposition.cpp does: arbitrary (possibly overlapping/nested) paths, a fill
// rule, Delaunay on/off and a Z callback. Internally it unions to a PolyTree then triangulates.
#include <cstdlib>

#include "fuzz_common.h"

using namespace pcgexfuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  const FillRule fr = ReadFillRule(fdp);
  const uint8_t flags = fdp.ConsumeIntegral<uint8_t>();
  const uint8_t mode = fdp.ConsumeIntegral<uint8_t>();
  size_t budget = 512;  // triangulation is superlinear
  Paths64 paths = ReadPaths(fdp, mode, 0, budget);

  Paths64 tris;
  TriangulateResult r = TriangulateWithHoles(paths, tris, fr, flags & 1,
                                             (flags & 2) ? ZCallback64(BlendZ) : nullptr);
  if (r == TriangulateResult::success) {
    // Documented contract (clipper.triangulation.h): each output path is a 3-point triangle.
    for (const Path64& t : tris)
      if (t.size() != 3) abort();
  }
  return 0;
}
