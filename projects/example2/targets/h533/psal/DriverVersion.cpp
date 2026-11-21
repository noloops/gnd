// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Version check of the driver library (firmware only; the simulation and the tests do not use minerva-h533).
// minerva-h533 checks minerva, which checks gnd. Checked for equality, no ranges.

#include "minerva/drv/Version.h"

static_assert(minerva::drv::kVersion == 8U, "example2 requires minerva-h533 version 8");
