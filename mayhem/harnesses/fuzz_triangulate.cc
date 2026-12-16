// Triangulate (raw paths, no pre-union) and TriangulatePolyTree on a Clipper64 union tree
// (clipper.triangulation.cpp). Raw input reaches the Delaunay class's `failed` /
// paths_intersect handling that TriangulateWithHoles' union normally hides.
#include <cstdlib>

#include "fuzz_common.h"

using namespace pcgexfuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  const uint8_t flags = fdp.ConsumeIntegral<uint8_t>();
  const uint8_t mode = fdp.ConsumeIntegral<uint8_t>();
  const FillRule fr = ReadFillRule(fdp);
  size_t budget = 512;
  Paths64 paths = ReadPaths(fdp, mode, 0, budget);

  Paths64 tris;
  if (Triangulate(paths, tris, flags & 1) == TriangulateResult::success)
    for (const Path64& t : tris)
      if (t.size() != 3) abort();

  Clipper64 c;
  if (flags & 4) c.SetZCallback(BlendZ);
  c.AddSubject(paths);
  PolyTree64 tree;
  if (c.Execute(ClipType::Union, fr, tree)) {
    Paths64 tris2;
    if (TriangulatePolyTree(tree, tris2, flags & 2) == TriangulateResult::success)
      for (const Path64& t : tris2)
        if (t.size() != 3) abort();
  }
  return 0;
}
