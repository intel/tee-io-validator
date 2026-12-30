/**
 *  Copyright Notice:
 *  Copyright 2026 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#ifndef __TEEIO_VERSION_H__
#define __TEEIO_VERSION_H__

/*
 * Single source of truth for the version of the repository, printed by
 * teeio_validator, lside and setide. Bump it as described in CONTRIBUTING.md;
 * .github/scripts/release.sh parses the four lines below. TEEIO_VERSION_RC
 * N > 0 makes the version the release candidate <MAJOR.MINOR.PATCH>-rc.N,
 * 0 the final release. A commit on main that changes the version is tagged
 * and released by .github/workflows/release.yml.
 */
#define TEEIO_VERSION_MAJOR 0
#define TEEIO_VERSION_MINOR 4
#define TEEIO_VERSION_PATCH 0
#define TEEIO_VERSION_RC 1

#define TEEIO_VERSION_STRINGIFY_(x) #x
#define TEEIO_VERSION_STRINGIFY(x) TEEIO_VERSION_STRINGIFY_(x)

#if TEEIO_VERSION_RC > 0
#define TEEIO_VERSION_PRERELEASE "-rc." TEEIO_VERSION_STRINGIFY(TEEIO_VERSION_RC)
#else
#define TEEIO_VERSION_PRERELEASE ""
#endif

/* "<MAJOR>.<MINOR>.<PATCH>" or "<MAJOR>.<MINOR>.<PATCH>-rc.<N>" */
#define TEEIO_VERSION_STRING                                    \
    TEEIO_VERSION_STRINGIFY(TEEIO_VERSION_MAJOR) "."            \
    TEEIO_VERSION_STRINGIFY(TEEIO_VERSION_MINOR) "."            \
    TEEIO_VERSION_STRINGIFY(TEEIO_VERSION_PATCH)                \
    TEEIO_VERSION_PRERELEASE

#endif
