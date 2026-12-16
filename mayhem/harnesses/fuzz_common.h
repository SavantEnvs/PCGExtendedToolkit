// Shared input decoding for the PCGEx Clipper2 harnesses.
//
// PCGEx feeds Clipper2 with PCG point geometry: each path is a point list whose coordinates are
// scaled to int64 by a precision factor, and whose Z carries a source tag (path index << 32 |
// point index) that the Z callback blends at intersections (PCGExClipper2Processor.cpp). The
// decoder mirrors that: a coordinate mode byte (small grid for collinear/degenerate geometry, or
// wide 32-bit values well inside Clipper2's documented +-4.6e18 range), then paths.
#pragma once
#include <cstddef>
#include <cstdint>
#include <fuzzer/FuzzedDataProvider.h>

#include "Clipper2Lib/clipper.h"

namespace pcgexfuzz {

using namespace PCGExClipper2Lib;

constexpr size_t kMaxPaths = 12;
constexpr size_t kMaxPointsPerPath = 96;
constexpr size_t kMaxTotalPoints = 1024;

inline int64_t Coord(FuzzedDataProvider& fdp, uint8_t mode) {
  switch (mode % 3) {
    case 0: return fdp.ConsumeIntegralInRange<int64_t>(-16, 16);           // dense grid
    case 1: return static_cast<int64_t>(fdp.ConsumeIntegral<int16_t>());   // medium
    default: return static_cast<int64_t>(fdp.ConsumeIntegral<int32_t>());  // wide
  }
}

// Reads up to kMaxPaths paths, tagging Z like PCGEx does. tag_base separates operand groups.
inline Paths64 ReadPaths(FuzzedDataProvider& fdp, uint8_t mode, uint32_t tag_base,
                         size_t& budget) {
  Paths64 paths;
  size_t n_paths = fdp.ConsumeIntegralInRange<size_t>(0, kMaxPaths);
  for (size_t p = 0; p < n_paths && budget > 0 && fdp.remaining_bytes() > 0; ++p) {
    size_t n_pts = fdp.ConsumeIntegralInRange<size_t>(0, kMaxPointsPerPath);
    if (n_pts > budget) n_pts = budget;
    budget -= n_pts;
    Path64 path;
    path.reserve(n_pts);
    for (size_t i = 0; i < n_pts && fdp.remaining_bytes() > 0; ++i) {
      int64_t x = Coord(fdp, mode);
      int64_t y = Coord(fdp, mode);
      int64_t z = (static_cast<int64_t>(tag_base + p) << 32) | static_cast<int64_t>(i);
      path.emplace_back(x, y, z);
    }
    paths.push_back(std::move(path));
  }
  return paths;
}

// Same shape as PCGEx's intersection callback: the new vertex inherits a blend of the two
// edges' source tags, so Z must stay a pure function of its inputs.
inline void BlendZ(const Point64& e1bot, const Point64& e1top, const Point64& e2bot,
                   const Point64& e2top, Point64& pt) {
  pt.z = (e1bot.z ^ e2top.z) + (e2bot.z ^ e1top.z);
}

inline FillRule ReadFillRule(FuzzedDataProvider& fdp) {
  return static_cast<FillRule>(fdp.ConsumeIntegralInRange<int>(0, 3));
}

}  // namespace pcgexfuzz
