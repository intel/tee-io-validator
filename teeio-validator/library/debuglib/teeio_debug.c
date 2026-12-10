/**
 *  Copyright Notice:
 *  Copyright 2023-2024 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <assert.h>
#include <stdarg.h>
#include "teeio_debug.h"
#include "helperlib.h"

#define IDE_MAX_LOG_MESSAGE_LENGTH  1024

extern FILE* m_logfile;
extern TEEIO_DEBUG_LEVEL g_debug_level;

const char* m_ide_log_level[] = {
  "error",
  "warn",
  "info",
  "verbose"
};

#define TIME_STAMP_LENGTH 64
char m_timestamp[TIME_STAMP_LENGTH];

#define TEEIO_RECORDED_DETAIL_LENGTH 256

static bool m_library_mode = false;
static teeio_log_cb_t m_log_cb = NULL;
static void *m_log_ctx = NULL;

static teeio_status_t m_recorded_status = TEEIO_STATUS_SUCCESS;
static char m_recorded_detail[TEEIO_RECORDED_DETAIL_LENGTH];
static bool m_recorded_assert = false;
static char m_recorded_assert_detail[TEEIO_RECORDED_DETAIL_LENGTH];

void teeio_debug_set_library_mode(bool enable)
{
  m_library_mode = enable;
}

bool teeio_debug_is_library_mode(void)
{
  return m_library_mode;
}

void teeio_debug_set_log_callback(teeio_log_cb_t cb, void *ctx)
{
  m_log_cb = cb;
  m_log_ctx = ctx;
}

// In library mode the output is not formatted at all if nobody receives it.
bool teeio_output_dropped(void)
{
  return m_library_mode && m_log_cb == NULL;
}

/**
 * The output switch. Returns true if the message was handled in library mode
 * (forwarded to the log callback or dropped). Returns false in console mode;
 * the caller then prints the message as before.
 */
bool teeio_output_redirected(int level, const char *message)
{
  if(!m_library_mode) {
    return false;
  }

  if(m_log_cb != NULL) {
    m_log_cb((teeio_log_level_t)level, message, m_log_ctx);
  }

  return true;
}

void teeio_record_error(teeio_status_t status, const char *format, ...)
{
  va_list marker;

  if(status == TEEIO_STATUS_SUCCESS || m_recorded_status != TEEIO_STATUS_SUCCESS) {
    return;
  }

  m_recorded_status = status;
  m_recorded_detail[0] = '\0';
  if(format != NULL) {
    va_start(marker, format);
    vsnprintf(m_recorded_detail, sizeof(m_recorded_detail), format, marker);
    va_end(marker);
  }
}

teeio_status_t teeio_get_recorded_error(char *detail, size_t detail_size)
{
  if(detail != NULL && detail_size > 0) {
    snprintf(detail, detail_size, "%s", m_recorded_status == TEEIO_STATUS_SUCCESS ? "" : m_recorded_detail);
  }
  return m_recorded_status;
}

bool teeio_get_recorded_assert(char *detail, size_t detail_size)
{
  if(detail != NULL && detail_size > 0) {
    snprintf(detail, detail_size, "%s", m_recorded_assert ? m_recorded_assert_detail : "");
  }
  return m_recorded_assert;
}

void teeio_clear_recorded_error(void)
{
  m_recorded_status = TEEIO_STATUS_SUCCESS;
  m_recorded_detail[0] = '\0';
  m_recorded_assert = false;
  m_recorded_assert_detail[0] = '\0';
}

TEEIO_DEBUG_LEVEL get_ide_log_level_from_string(const char* debug_level)
{
  if(debug_level == NULL) {
    return TEEIO_DEBUG_WARN;
  }

  for(int i = 0; i < TEEIO_DEBUG_NUM; i++) {
    if(strcmp(debug_level, m_ide_log_level[i]) == 0) {
      return i;
    }
  }
  return TEEIO_DEBUG_WARN;
}

const char* get_ide_log_level_string(TEEIO_DEBUG_LEVEL debug_level)
{
  if(debug_level > TEEIO_DEBUG_NUM) {
    return "na";
  }

  return m_ide_log_level[debug_level];
}

char * current_time()
{
    char buf[TIME_STAMP_LENGTH/2];
    struct timeval currentTime;
    gettimeofday(&currentTime, NULL);

    // Extract milliseconds
    long milliseconds = currentTime.tv_usec / 1000;

    // Convert to local time
    time_t rawtime = currentTime.tv_sec;
    struct tm *localTime = localtime(&rawtime);

    strftime(buf, TIME_STAMP_LENGTH/2, "%Y-%m-%d %H:%M:%S", localTime);
    snprintf(m_timestamp, TIME_STAMP_LENGTH, "%s.%03ld", buf, milliseconds);
    return m_timestamp;
}

void teeio_debug_print(int debug_level, const char *format, ...)
{
    char buffer[IDE_MAX_LOG_MESSAGE_LENGTH] = {0};
    va_list marker;

    if (debug_level > g_debug_level || teeio_output_dropped()) {
        return;
    }

    va_start(marker, format);

    vsnprintf(buffer, sizeof(buffer), format, marker);

    va_end(marker);

    if (teeio_output_redirected(debug_level, buffer)) {
        return;
    }

    char* timestamp = current_time();

    printf("[%s][%s] %s", timestamp, get_ide_log_level_string(debug_level), buffer);

    if(m_logfile) {
        fprintf(m_logfile, "[%s][%s] %s", timestamp, get_ide_log_level_string(debug_level), buffer);
        fflush(m_logfile);
    }
}

void teeio_print(const char *format, ...)
{
    char buffer[IDE_MAX_LOG_MESSAGE_LENGTH] = {0};
    va_list marker;

    if (teeio_output_dropped()) {
        return;
    }

    va_start(marker, format);

    vsnprintf(buffer, sizeof(buffer), format, marker);

    va_end(marker);

    if (teeio_output_redirected(TEEIO_LOG_LEVEL_PRINT, buffer)) {
        return;
    }

    char* timestamp = current_time();
    printf("[%s] %s", timestamp, buffer);
    if(m_logfile) {
        fprintf(m_logfile, "[%s] %s", timestamp, buffer);
        fflush(m_logfile);
    }
}


#ifdef TEEIO_ASSERT_ENABLE
#define TEEIO_ASSERT_NATIVE 0
#define TEEIO_ASSERT_DEADLOOP 1
#define TEEIO_ASSERT_BREAKPOINT 2

#ifndef IDE_ASSERT_CONFIG
#define IDE_ASSERT_CONFIG TEEIO_ASSERT_DEADLOOP
#endif

void debug_lib_assert(const char* which_assert, const char *file_name, int line_number, const char *description)
{
    // In library mode an assertion is reported through the status path
    // (TEEIO_STATUS_INTERNAL_ERROR). It never prints, aborts or hangs.
    if (m_library_mode) {
        if (!m_recorded_assert) {
            m_recorded_assert = true;
            snprintf(m_recorded_assert_detail, sizeof(m_recorded_assert_detail), "%s: %s(%d): %s",
                     which_assert, file_name, line_number, description);
        }
        return;
    }

    printf("%s: %s(%d): %s\n", which_assert, file_name, (int32_t)(uint32_t)line_number,
           description);

#if (IDE_ASSERT_CONFIG == TEEIO_ASSERT_DEADLOOP)
    {
        volatile int32_t ___i = 1;
        while (___i)
            ;
    }
#elif (IDE_ASSERT_CONFIG == TEEIO_ASSERT_BREAKPOINT)
#if defined(_MSC_EXTENSIONS)
    __debugbreak();
#endif
#if defined(__GNUC__)
    __asm__ __volatile__ ("int $3");
#endif
#endif

    assert(false);
}

void teeio_assert(const char *file_name, int line_number, const char *description)
{
  debug_lib_assert("TEEIO_ASSERT", file_name, line_number, description);
}
#endif /* TEEIO_ASSERT_ENABLE */