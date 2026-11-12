#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/filesystem.h>
#include <nanobind/stl/string.h>
#include <xev/resource/scene.h>

namespace nb = nanobind;
using namespace nb::literals;

NB_MODULE(xev, m) {
  m.doc() = "xev python module";
}
