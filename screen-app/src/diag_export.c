/*
 * Diagnostics export.
 *
 * Copies the files that after-sales support needs into a new folder on the
 * USB drive, so the owner can send them along with a support request:
 *
 *   <usb>/phrozen_diag_<YYYYmmdd-HHMMSS>/
 *     manifest.txt   firmware version, board, export time, file list
 *     logs/          klippy.log (and rotated copies), moonraker.log
 *     config/        every *.cfg in printer_data/config
 *     config/history earlier configuration versions kept on this printer
 *     firmware/      firmware version records kept on this printer
 *
 * Nothing is sent over the network. Wi-Fi settings and device credentials
 * are not included.
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

#include "Global.h"

#ifndef BUILD_ID
#define BUILD_ID "unknown"
#endif
#ifndef FIRMWARE_VARIANT
#define FIRMWARE_VARIANT "oss"
#endif

#define DIAG_HOME "/home/" LO_PATH_S
#define DIAG_LOGS DIAG_HOME "/printer_data/logs"
#define DIAG_CONFIG DIAG_HOME "/printer_data/config"

struct diag_ctx {
    char root[256];
    FILE *manifest;
    int copied;
    int failed;
};

static int copy_file_quiet(const char *src, const char *dst)
{
    char buf[8192];
    size_t n;
    int rc = 0;
    FILE *in = fopen(src, "rb");
    FILE *out;

    if (!in)
        return -1;
    out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return -1;
    }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            rc = -1;
            break;
        }
    }
    if (ferror(in))
        rc = -1;
    fclose(in);
    if (fclose(out) != 0)
        rc = -1;
    return rc;
}

/* Copies src to <root>/<sub>/<name> and lists it in the manifest. */
static void diag_add(struct diag_ctx *c, const char *src, const char *sub, const char *name)
{
    char dst[512], when[32];
    struct stat st;
    struct tm tm_utc;

    if (stat(src, &st) != 0 || !S_ISREG(st.st_mode))
        return;
    snprintf(dst, sizeof(dst), "%s/%s/%s", c->root, sub, name);
    if (copy_file_quiet(src, dst) != 0) {
        c->failed++;
        fprintf(c->manifest, "  FAILED  %s/%s  <- %s (%s)\n", sub, name, src, strerror(errno));
        return;
    }
    c->copied++;
    gmtime_r(&st.st_mtime, &tm_utc);
    strftime(when, sizeof(when), "%Y-%m-%dT%H:%M:%SZ", &tm_utc);
    fprintf(c->manifest, "  %10lld  %s  %s/%s  <- %s\n",
            (long long)st.st_size, when, sub, name, src);
}

static int has_suffix(const char *s, const char *suffix)
{
    size_t ls = strlen(s), lx = strlen(suffix);
    return ls >= lx && strcmp(s + ls - lx, suffix) == 0;
}

static void diag_add_dir(struct diag_ctx *c, const char *dir, const char *sub,
                         const char *prefix, const char *suffix)
{
    char src[512];
    struct dirent *e;
    DIR *d = opendir(dir);

    if (!d)
        return;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.')
            continue;
        if (prefix && strncmp(e->d_name, prefix, strlen(prefix)) != 0)
            continue;
        if (suffix && !has_suffix(e->d_name, suffix))
            continue;
        snprintf(src, sizeof(src), "%s/%s", dir, e->d_name);
        diag_add(c, src, sub, e->d_name);
    }
    closedir(d);
}

static void write_header(struct diag_ctx *c, const char *stamp)
{
    struct utsname u;
    FILE *f;
    char line[128];

    fprintf(c->manifest, "ARCO diagnostics export\n");
    fprintf(c->manifest, "exported   %s\n", stamp);
    fprintf(c->manifest, "firmware   %s %s (FW_VERSION %d, build %s)\n",
            FIRMWARE_VARIANT, SOFTVERSION_DATA, FW_VERSION, BUILD_ID);
    fprintf(c->manifest, "board      %s\n", LO_PATH_S);
    if (uname(&u) == 0)
        fprintf(c->manifest, "kernel     %s %s %s\n", u.sysname, u.release, u.machine);
    f = fopen("/proc/uptime", "r");
    if (f) {
        if (fgets(line, sizeof(line), f))
            fprintf(c->manifest, "uptime     %s", line);
        fclose(f);
    }
    fprintf(c->manifest, "\nfiles (size, last modified UTC, path, source):\n");
}

/*
 * Returns the number of files copied, or -1 if the export folder could not
 * be created (no USB drive, read-only drive).
 */
int diag_export_to_usb(const char *usb_path)
{
    struct diag_ctx c;
    char path[512], stamp[32], name[32];
    time_t now = time(NULL);
    struct tm tm_local, tm_utc;
    size_t len;
    int n;

    memset(&c, 0, sizeof(c));
    localtime_r(&now, &tm_local);
    gmtime_r(&now, &tm_utc);
    strftime(name, sizeof(name), "%Y%m%d-%H%M%S", &tm_local);
    strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%SZ", &tm_utc);

    snprintf(c.root, sizeof(c.root), "%s", usb_path);
    len = strlen(c.root);
    while (len > 1 && c.root[len - 1] == '/')
        c.root[--len] = '\0';
    snprintf(c.root + len, sizeof(c.root) - len, "/phrozen_diag_%s", name);

    if (mkdir(c.root, 0755) != 0 && errno != EEXIST) {
        printf("[diag_export] cannot create %s: %s\n", c.root, strerror(errno));
        return -1;
    }
    snprintf(path, sizeof(path), "%s/logs", c.root);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/config", c.root);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/firmware", c.root);
    mkdir(path, 0755);

    snprintf(path, sizeof(path), "%s/manifest.txt", c.root);
    c.manifest = fopen(path, "w");
    if (!c.manifest) {
        printf("[diag_export] cannot write %s: %s\n", path, strerror(errno));
        return -1;
    }
    write_header(&c, stamp);

    diag_add_dir(&c, DIAG_LOGS, "logs", "klippy.log", NULL);
    diag_add(&c, DIAG_LOGS "/moonraker.log", "logs", "moonraker.log");
    diag_add_dir(&c, DIAG_CONFIG, "config", NULL, ".cfg");
    diag_add(&c, DIAG_HOME "/hdlDat/firmware_history.log", "firmware", "history_a.log");
    diag_add(&c, DIAG_HOME "/.local/share/phrozen/firmware_history.log", "firmware", "history_b.log");
    snprintf(path, sizeof(path), "%s/config/history", c.root);
    n = cfg_archive_copy_to(path);
    fprintf(c.manifest, "  config/history/: %d files (earlier configuration versions, see index.log)\n", n);
    if (n > 0)
        c.copied += n;

    fprintf(c.manifest, "\n%d copied, %d failed\n", c.copied, c.failed);
    fclose(c.manifest);
    sync();
    printf("[diag_export] %s: %d copied, %d failed\n", c.root, c.copied, c.failed);
    return c.copied;
}
