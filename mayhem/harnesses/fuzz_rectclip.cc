// RectClip64 / RectClipLines64 (clipper.rectclip.cpp), PCGEx's rect-clip node: a rectangle and
// arbitrary closed paths (polygon clip) or the same paths as polylines (line clip).
#include <algorithm>

#include "fuzz_common.h"

using namespace pcgexfuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  const uint8_t mode = fdp.ConsumeIntegral<uint8_t>();
  int64_t l = Coord(fdp, mode), t = Coord(fdp, mode), r = Coord(fdp, mode), b = Coord(fdp, mode);
  // Rect64(l, t, r, b) expects l <= r and t <= b (clipper.core.h); PCGEx builds it from bounds.
  if (l > r) std::swap(l, r);
  if (t > b) std::swap(t, b);
  const Rect64 rect(l, t, r, b);
  size_t budget = kMaxTotalPoints;
  Paths64 paths = ReadPaths(fdp, mode, 0, budget);

  RectClip64 rc(rect);
  Paths64 a = rc.Execute(paths);
  RectClipLines64 rcl(rect);
  Paths64 lines = rcl.Execute(paths);
  (void)a;
  (void)lines;
  return 0;
}
