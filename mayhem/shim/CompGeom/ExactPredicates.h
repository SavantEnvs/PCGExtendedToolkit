// Stand-in for UE GeometryCore's CompGeom/ExactPredicates.h, which wraps Jonathan Shewchuk's
// adaptive-precision predicates. This forwards to the same public-domain predicates.c
// (built once into /opt/toolchains/deps/shewchuk-predicates by mayhem/Dockerfile), so the
// vendored delaunator.hpp sees the exact sign results it relies on.
#pragma once
extern "C" {
double orient2d(double* pa, double* pb, double* pc);
double incircle(double* pa, double* pb, double* pc, double* pd);
void exactinit(void);
}
namespace UE::Geometry::ExactPredicates {
inline void GlobalInit() { exactinit(); }
inline double Orient2D(const double* a, const double* b, const double* c) {
  return orient2d(const_cast<double*>(a), const_cast<double*>(b), const_cast<double*>(c));
}
inline double InCircle(const double* a, const double* b, const double* c, const double* d) {
  return incircle(const_cast<double*>(a), const_cast<double*>(b), const_cast<double*>(c),
                  const_cast<double*>(d));
}
}  // namespace UE::Geometry::ExactPredicates
