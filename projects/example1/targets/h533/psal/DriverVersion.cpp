// Version check of the driver library (firmware only; the simulation and the tests do not use minerva-h533).
// minerva-h533 checks minerva, which checks gnd. Checked for equality, no ranges.

#include "minerva/drv/Version.h"

static_assert(minerva::drv::kVersion == 8U, "example1 requires minerva-h533 version 8");
