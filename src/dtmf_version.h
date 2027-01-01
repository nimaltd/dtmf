/**
 * @file        dtmf_version.h
 * @brief       The version of dtmf, written by libNIMA from libnima.yml.
 *
 * Change version: in libnima.yml, not this file. libNIMA writes it again on every
 * install, and its editor whenever it saves libnima.yml.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DTMF_VERSION_H
#define DTMF_VERSION_H

#define DTMF_VERSION_MAJOR      2
#define DTMF_VERSION_MINOR      0
#define DTMF_VERSION_PATCH      0

/** The version as one number, for #if DTMF_VERSION >= DTMF_VERSION_OF(1, 2, 0). */
#define DTMF_VERSION_OF(major, minor, patch)  ((major) * 65536UL + (minor) * 256UL + (patch))
#define DTMF_VERSION            DTMF_VERSION_OF(DTMF_VERSION_MAJOR, DTMF_VERSION_MINOR, DTMF_VERSION_PATCH)

/** The version as text, such as "1.2.0", made from the three numbers. */
#define DTMF_VERSION_STRING     DTMF_VERSION_TEXT(DTMF_VERSION_MAJOR) "." \
                                DTMF_VERSION_TEXT(DTMF_VERSION_MINOR) "." \
                                DTMF_VERSION_TEXT(DTMF_VERSION_PATCH)
#define DTMF_VERSION_TEXT(x)    DTMF_VERSION_TEXT_(x)
#define DTMF_VERSION_TEXT_(x)   #x

#endif /* DTMF_VERSION_H */
