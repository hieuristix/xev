#include <nanobind/nanobind.h>

namespace nb = nanobind;

NB_MODULE(xev, m) {
  m.doc() = "xev python module";
}
