// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Version check of the libraries used by the platform-independent code (all builds: firmware, simulation, tests).
// Each Version.h checks the library directly below it, so every version error points to this file (or to
// DriverVersion.cpp in the firmware, or to kojin/GndVersion.cpp for the generated code). Checked for equality, no
// ranges.

#include "minerva/Version.h"

static_assert(minerva::kVersion == 5U, "example2 requires minerva version 5");
