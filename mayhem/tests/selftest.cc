// Known-answer tests for the two geometry libraries PCGEx vendors (Clipper2 and Delaunator).
// Upstream ships no test suite (it is a UE plugin); these assert exact areas, triangle counts and
// Z propagation on hand-computed inputs. Prints one "PASS <name>" / "FAIL <name>" per test and a
// final "SUMMARY passed=<p> failed=<f>" line that mayhem/test.sh checks against the expected count.
#include <cmath>
#include <cstdio>
#include <vector>

#include "Clipper2Lib/clipper.h"
#include "ThirdParty/Delaunator/include/delaunator.hpp"

using namespace PCGExClipper2Lib;

static int g_pass = 0, g_fail = 0;
static void Check(const char* name, bool ok) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
  (ok ? g_pass : g_fail)++;
}

static Path64 Square(int64_t x, int64_t y, int64_t s, int64_t tag = 0) {
  return Path64{Point64(x, y, tag), Point64(x + s, y, tag + 1), Point64(x + s, y + s, tag + 2),
                Point64(x, y + s, tag + 3)};
}
static double AbsArea(const Paths64& p) {
  double a = 0;
  for (const auto& q : p) a += std::fabs(Area(q));
  return a;
}
static Paths64 Bool(ClipType ct, const Paths64& s, const Paths64& c) {
  Clipper64 cl;
  cl.AddSubject(s);
  cl.AddClip(c);
  Paths64 out;
  cl.Execute(ct, FillRule::NonZero, out);
  return out;
}

int main() {
  UE::Geometry::ExactPredicates::GlobalInit();
  const Paths64 A{Square(0, 0, 10)}, B{Square(5, 5, 10)};

  Check("clipper_union_area", AbsArea(Bool(ClipType::Union, A, B)) == 175.0);
  Check("clipper_intersection_area", AbsArea(Bool(ClipType::Intersection, A, B)) == 25.0);
  Check("clipper_difference_area", AbsArea(Bool(ClipType::Difference, A, B)) == 75.0);
  Check("clipper_xor_area", AbsArea(Bool(ClipType::Xor, A, B)) == 150.0);
  {
    Paths64 i = Bool(ClipType::Intersection, A, B);
    Check("clipper_intersection_shape", i.size() == 1 && i[0].size() == 4);
  }
  {
    // Disjoint squares stay two polygons; a nested square becomes a hole in the PolyTree.
    Check("clipper_union_disjoint", Bool(ClipType::Union, A, Paths64{Square(100, 0, 10)}).size() == 2);
    Clipper64 cl;
    cl.AddSubject(Paths64{Square(0, 0, 30), Square(10, 10, 10)});
    PolyTree64 tree;
    cl.Execute(ClipType::Union, FillRule::EvenOdd, tree);
    Check("clipper_polytree_hole", tree.Count() == 1 && tree[0]->Count() == 1 &&
                                       tree[0]->Child(0)->IsHole() &&
                                       std::fabs(tree.Area()) == 800.0);
  }
  {
    // Z callback: every intersection vertex is produced by the callback.
    Clipper64 cl;
    int calls = 0;
    cl.SetZCallback([&](const Point64&, const Point64&, const Point64&, const Point64&, Point64& pt) {
      ++calls;
      pt.z = 4242;
    });
    cl.AddSubject(A);
    cl.AddClip(B);
    Paths64 out;
    cl.Execute(ClipType::Intersection, FillRule::NonZero, out);
    int tagged = 0;
    for (const auto& p : out)
      for (const auto& v : p) tagged += (v.z == 4242);
    Check("clipper_zcallback", calls == 2 && tagged == 2);
  }
  {
    // Open path clipped by a square keeps only the inside segment.
    Clipper64 cl;
    cl.AddOpenSubject(Paths64{Path64{Point64(-5, 5, 0), Point64(15, 5, 0)}});
    cl.AddClip(A);
    Paths64 closed, open;
    cl.Execute(ClipType::Intersection, FillRule::NonZero, closed, open);
    bool ok = closed.empty() && open.size() == 1 && open[0].size() == 2;
    if (ok) {
      int64_t x0 = std::min(open[0][0].x, open[0][1].x), x1 = std::max(open[0][0].x, open[0][1].x);
      ok = x0 == 0 && x1 == 10 && open[0][0].y == 5;
    }
    Check("clipper_open_path_clip", ok);
  }
  {
    ClipperOffset co(2.0);
    co.AddPaths(A, JoinType::Miter, EndType::Polygon);
    Paths64 out;
    co.Execute(5.0, out);
    Check("offset_miter_grow", out.size() == 1 && AbsArea(out) == 400.0);
    ClipperOffset co2;
    co2.AddPaths(A, JoinType::Square, EndType::Polygon);
    Paths64 out2;
    co2.Execute(-2.0, out2);
    Check("offset_shrink", out2.size() == 1 && AbsArea(out2) == 36.0);
    ClipperOffset co3;
    co3.AddPaths(A, JoinType::Square, EndType::Polygon);
    Paths64 out3;
    co3.Execute(-6.0, out3);
    Check("offset_shrink_vanish", out3.empty());
    ClipperOffset co4;
    co4.AddPath(Path64{Point64(0, 0, 0), Point64(10, 0, 0)}, JoinType::Miter, EndType::Butt);
    Paths64 out4;
    co4.Execute(1.0, out4);
    Check("offset_open_butt", out4.size() == 1 && AbsArea(out4) == 20.0);
  }
  {
    RectClip64 rc(Rect64(0, 0, 4, 4));
    Paths64 r = rc.Execute(Paths64{Square(-10, -10, 30)});
    Check("rectclip_cover", r.size() == 1 && AbsArea(r) == 16.0);
    Paths64 r2 = rc.Execute(Paths64{Square(2, 2, 10)});
    Check("rectclip_partial", r2.size() == 1 && AbsArea(r2) == 4.0);
    RectClipLines64 rl(Rect64(0, 0, 4, 4));
    Paths64 l = rl.Execute(Paths64{Path64{Point64(-3, 2, 0), Point64(9, 2, 0)}});
    bool ok = l.size() == 1 && l[0].size() == 2;
    if (ok) {
      int64_t x0 = std::min(l[0][0].x, l[0][1].x), x1 = std::max(l[0][0].x, l[0][1].x);
      ok = x0 == 0 && x1 == 4;
    }
    Check("rectcliplines_segment", ok);
  }
  {
    Paths64 tris;
    TriangulateResult r = Triangulate(A, tris, true);
    Check("triangulate_square", r == TriangulateResult::success && tris.size() == 2 &&
                                    AbsArea(tris) == 100.0);
    Paths64 tris2;
    TriangulateResult r2 = TriangulateWithHoles(Paths64{Square(0, 0, 30), Square(10, 10, 10)},
                                                tris2, FillRule::EvenOdd, true);
    bool all3 = true;
    for (const auto& t : tris2) all3 &= t.size() == 3;
    Check("triangulate_with_hole", r2 == TriangulateResult::success && tris2.size() == 8 &&
                                       all3 && AbsArea(tris2) == 800.0);
    Paths64 tris3;
    Check("triangulate_empty", Triangulate(Paths64{}, tris3, true) == TriangulateResult::no_polygons);
  }
  {
    std::vector<double> sq{0, 0, 10, 0, 10, 10, 0, 10};
    // get_hull_area() is the shoelace sum without the 1/2 (as in upstream delaunator-cpp).
    delaunator::Delaunator d(sq);
    Check("delaunator_square", !d.runtime_error && d.triangles.size() == 6 &&
                                   std::fabs(d.get_hull_area()) == 200.0);
    std::vector<double> grid;
    for (int y = 0; y < 3; ++y)
      for (int x = 0; x < 3; ++x) {
        grid.push_back(x);
        grid.push_back(y);
      }
    delaunator::Delaunator g(grid);
    size_t interior = 0;
    for (size_t h : g.halfedges) interior += (h != delaunator::INVALID_INDEX);
    Check("delaunator_grid", !g.runtime_error && g.triangles.size() == 24 && interior == 16 &&
                                 std::fabs(g.get_hull_area()) == 8.0);
    std::vector<double> line{0, 0, 1, 1, 2, 2, 3, 3};
    delaunator::Delaunator c(line);
    Check("delaunator_collinear", c.triangles.empty());
  }

  std::printf("SUMMARY passed=%d failed=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
