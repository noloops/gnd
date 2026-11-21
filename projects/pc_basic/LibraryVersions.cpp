// Version check of gnd, the only library of this example. Checked for equality, no ranges.

#include "gnd/Version.h"

static_assert(gnd::kVersion == 2U, "pc_basic requires gnd version 2");
