/*
 * Firmware provenance record.
 *
 * Appends one line per firmware build that has run on this printer to a
 * history file in the user's home directory. The files live outside
 * klipper/klippy/extras/phrozen_dev, so they are kept when the firmware
 * package is replaced by a later update. The record contains no personal
 * data and is never sent anywhere by this program.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "Global.h"

#ifndef BUILD_ID
#define BUILD_ID "unknown"
#endif
#ifndef FIRMWARE_VARIANT
#define FIRMWARE_VARIANT "oss"
#endif

#define FW_HOME "/home/" LO_PATH_S

static const char *const history_files[] = {
    FW_HOME "/hdlDat/firmware_history.log",
    FW_HOME "/.local/share/phrozen/firmware_history.log",
};

static void make_parent_dirs(const char *path)
{
    char dir[256];
    char *p;

    snprintf(dir, sizeof(dir), "%s", path);
    p = strrchr(dir, '/');
    if (!p)
        return;
    *p = '\0';
    for (p = dir + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(dir, 0755);
            *p = '/';
        }
    }
    mkdir(dir, 0755);
}

/* Returns 1 if this build is already the last entry of the file. */
static int already_recorded(const char *path, const char *tag)
{
    char line[256], last[256] = "";
    FILE *f = fopen(path, "r");

    if (!f)
        return 0;
    while (fgets(line, sizeof(line), f))
        snprintf(last, sizeof(last), "%s", line);
    fclose(f);
    return strstr(last, tag) != NULL;
}

void fw_provenance_record(void)
{
    char tag[128], stamp[32];
    time_t now = time(NULL);
    struct tm tm_utc;
    size_t i;

    snprintf(tag, sizeof(tag), "firmware=%s version=%s build=%s board=%s",
             FIRMWARE_VARIANT, SOFTVERSION_DATA, BUILD_ID, LO_PATH_S);
    gmtime_r(&now, &tm_utc);
    strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%SZ", &tm_utc);

    for (i = 0; i < sizeof(history_files) / sizeof(history_files[0]); i++) {
        FILE *f;

        if (already_recorded(history_files[i], tag))
            continue;
        make_parent_dirs(history_files[i]);
        f = fopen(history_files[i], "a");
        if (!f) {
            printf("[fw_provenance] cannot write %s: %s\n", history_files[i], strerror(errno));
            continue;
        }
        fprintf(f, "%s %s\n", stamp, tag);
        fclose(f);
    }
}
