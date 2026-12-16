// Clipper64 boolean operations (clipper.engine.cpp), driven like PCGExClipper2Processor.cpp:
// closed subjects, open subjects and clips with a Z callback, executed to both Paths64 and
// PolyTree64.
#include "fuzz_common.h"

using namespace pcgexfuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  FuzzedDataProvider fdp(data, size);
  const ClipType ct = static_cast<ClipType>(fdp.ConsumeIntegralInRange<int>(0, 4));
  const FillRule fr = ReadFillRule(fdp);
  const uint8_t flags = fdp.ConsumeIntegral<uint8_t>();
  const uint8_t mode = fdp.ConsumeIntegral<uint8_t>();
  size_t budget = kMaxTotalPoints;
  Paths64 subjects = ReadPaths(fdp, mode, 0, budget);
  Paths64 open_subjects = ReadPaths(fdp, mode, 100, budget);
  Paths64 clips = ReadPaths(fdp, mode, 200, budget);

  {
    Clipper64 c;
    c.PreserveCollinear(flags & 1);
    c.ReverseSolution(flags & 2);
    if (flags & 4) c.SetZCallback(BlendZ);
    c.AddSubject(subjects);
    c.AddOpenSubject(open_subjects);
    c.AddClip(clips);
    Paths64 closed, open;
    c.Execute(ct, fr, closed, open);
  }
  {
    Clipper64 c;
    c.PreserveCollinear(flags & 8);
    if (flags & 16) c.SetZCallback(BlendZ);
    c.AddSubject(subjects);
    c.AddOpenSubject(open_subjects);
    c.AddClip(clips);
    PolyTree64 tree;
    Paths64 open;
    if (c.Execute(ct, fr, tree, open)) {
      Paths64 flat = PolyTreeToPaths64(tree);
      (void)Area(flat);
    }
  }
  if (flags & 32) {
    // SimplifyPaths is the header helper PCGEx applies to clipper output.
    Paths64 s = SimplifyPaths(subjects, static_cast<double>(flags >> 6) + 0.5, true);
    (void)s;
  }
  return 0;
}
