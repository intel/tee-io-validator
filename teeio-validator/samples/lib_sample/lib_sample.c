/**
 *  Copyright Notice:
 *  Copyright 2026 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

/*
 * Sample consumer of libteeio_validator. It only uses the public header.
 *
 * Usage:
 *   lib_sample [-q] [-v] [-n <rounds>] [-g <category>] [-t <top_id> -c <config_id> -s <case>] <ide_test.ini>
 *
 *   -q  quiet: the sample prints nothing, the status is the exit code
 *   -v  print the library log output to stderr (through the log callback)
 *   -n  call the API <rounds> times in one process (default 1)
 *   -g  run the test suites of one TEEIO_TEST_CATEGORY (0 = PCIe IDE) with teeio_validate_category()
 *   -t/-c/-s  run one test case with teeio_validate_case() instead of teeio_validate()
 *
 * The exit code is the teeio_status_t of the last call.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "teeio_validator_lib.h"

static void log_to_stderr(teeio_log_level_t level, const char *message, void *ctx)
{
  (void)ctx;
  fprintf(stderr, "[lib:%d] %s", (int)level, message);
}

static void print_usage(void)
{
  printf("Usage: lib_sample [-q] [-v] [-n <rounds>] [-g <category>] [-t <top_id> -c <config_id> -s <case>] <ide_test.ini>\n");
}

int main(int argc, char *argv[])
{
  bool quiet = false;
  bool verbose = false;
  int rounds = 1;
  int top_id = 0;
  int config_id = 0;
  int category = -1;
  const char *case_name = NULL;
  const char *ini_path = NULL;
  teeio_status_t status = TEEIO_STATUS_INVALID_PARAMETER;

  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-q") == 0) {
      quiet = true;
    } else if (strcmp(argv[i], "-v") == 0) {
      verbose = true;
    } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
      rounds = atoi(argv[++i]);
    } else if (strcmp(argv[i], "-g") == 0 && i + 1 < argc) {
      category = atoi(argv[++i]);
    } else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
      top_id = atoi(argv[++i]);
    } else if (strcmp(argv[i], "-c") == 0 && i + 1 < argc) {
      config_id = atoi(argv[++i]);
    } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
      case_name = argv[++i];
    } else if (argv[i][0] != '-' && ini_path == NULL) {
      ini_path = argv[i];
    } else {
      if (!quiet) {
        print_usage();
      }
      return TEEIO_STATUS_INVALID_PARAMETER;
    }
  }

  if (ini_path == NULL || rounds <= 0) {
    if (!quiet) {
      print_usage();
    }
    return TEEIO_STATUS_INVALID_PARAMETER;
  }

  if (verbose) {
    teeio_set_log_callback(log_to_stderr, NULL);
  }

  if (!quiet) {
    printf("libteeio_validator API version %s\n", TEEIO_LIB_VERSION_STRING);
  }

  for (int round = 1; round <= rounds; round++) {
    IDE_TEST_CONFIG *config = (IDE_TEST_CONFIG *)calloc(1, sizeof(IDE_TEST_CONFIG));
    teeio_failure_info_t failure_info;

    if (config == NULL) {
      return TEEIO_STATUS_OUT_OF_MEMORY;
    }

    status = teeio_load_config_from_ini(ini_path, config);
    if (!quiet) {
      printf("[%d] teeio_load_config_from_ini(%s): %d (%s)\n", round, ini_path, (int)status,
             teeio_status_to_string(status));
    }

    if (status == TEEIO_STATUS_SUCCESS) {
      const char *api = "teeio_validate";
      if (case_name != NULL) {
        api = "teeio_validate_case";
        status = teeio_validate_case(config, top_id, config_id, case_name, &failure_info);
      } else if (category >= 0) {
        api = "teeio_validate_category";
        status = teeio_validate_category(config, (TEEIO_TEST_CATEGORY)category, &failure_info);
      } else {
        status = teeio_validate(config, &failure_info);
      }

      if (!quiet) {
        printf("[%d] %s: %d (%s)\n", round, api, (int)status, teeio_status_to_string(status));
        if (status != TEEIO_STATUS_SUCCESS) {
          printf("    stage=%d category=%d test_suite=%d top=%d config=%d (%s) case=%s assertion=%d\n",
                 (int)failure_info.stage, (int)failure_info.test_category, failure_info.test_suite_id,
                 failure_info.top_id, failure_info.config_id, failure_info.config_name,
                 failure_info.case_name, failure_info.assertion_id);
          printf("    message=%s\n", failure_info.message);
        }
      }
    }

    teeio_free_config(config);
    free(config);
  }

  return (int)status;
}
