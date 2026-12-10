/**
 *  Copyright Notice:
 *  Copyright 2023-2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#ifndef __IDE_LOG_H__
#define __IDE_LOG_H__

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "teeio_validator_lib.h"

typedef enum {
  TEEIO_DEBUG_ERROR = TEEIO_LOG_LEVEL_ERROR,
  TEEIO_DEBUG_WARN = TEEIO_LOG_LEVEL_WARN,
  TEEIO_DEBUG_INFO = TEEIO_LOG_LEVEL_INFO,
  TEEIO_DEBUG_VERBOSE = TEEIO_LOG_LEVEL_VERBOSE,
  TEEIO_DEBUG_NUM
} TEEIO_DEBUG_LEVEL;

void teeio_debug_print(int debug_level, const char *format, ...);
void teeio_print(const char *format, ...);
void teeio_assert(const char *file_name, int line_number,
                                 const char *description);

/*
 * Output switch used by teeio_debug_print, teeio_print, libspdm debug output
 * and teeio_assert. In console mode (default, CLI tools) output goes to stdout
 * and m_logfile. In library mode output is dropped or forwarded to the log
 * callback, and assertions neither print nor stop the program.
 */
void teeio_debug_set_library_mode(bool enable);
bool teeio_debug_is_library_mode(void);
void teeio_debug_set_log_callback(teeio_log_cb_t cb, void *ctx);

/*
 * Error tracking for the library status path.
 * teeio_record_error() is called where a failure is detected. The first
 * recorded error wins until teeio_clear_recorded_error() is called.
 */
void teeio_record_error(teeio_status_t status, const char *format, ...);
teeio_status_t teeio_get_recorded_error(char *detail, size_t detail_size);
// get the first TEEIO_ASSERT/LIBSPDM_ASSERT failure in library mode since the last clear
bool teeio_get_recorded_assert(char *detail, size_t detail_size);
void teeio_clear_recorded_error(void);

TEEIO_DEBUG_LEVEL get_ide_log_level_from_string(const char* debug_level);
const char* get_ide_log_level_string(TEEIO_DEBUG_LEVEL debug_level);

#define TEEIO_ASSERT_ENABLE

#ifdef TEEIO_ASSERT_ENABLE
#define TEEIO_ASSERT(expression) \
    do { \
        if (!(expression)) { \
            teeio_assert(__FILE__, __LINE__, #expression); \
        } \
    } while (false)
#else
#define TEEIO_ASSERT(expression)
#endif

#define TEEIO_DEBUG(expression) \
    do { \
        TEEIO_DEBUG_INTERNAL(expression); \
    } while (false)

#define TEEIO_DEBUG_PRINT_INTERNAL(debug_level, ...) \
    do { \
        teeio_debug_print(debug_level, ## __VA_ARGS__); \
    } while (false)

#define TEEIO_DEBUG_INTERNAL(expression) TEEIO_DEBUG_PRINT_INTERNAL expression

#define TEEIO_PRINT(expression) \
    do { \
        TEEIO_PRINT_INTERNAL(expression); \
    } while (false)

#define TEEIO_PRINT_INFO_INTERNAL(format, ...) \
    do { \
        teeio_print(format, ## __VA_ARGS__); \
    } while (false)

#define TEEIO_PRINT_INTERNAL(expression) TEEIO_PRINT_INFO_INTERNAL expression


#endif
