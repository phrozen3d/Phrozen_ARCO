/*
 * Configuration history.
 *
 * Keeps earlier versions of the Klipper configuration (every *.cfg in
 * printer_data/config, including Klipper's own printer-<date>.cfg backups)
 * so a working configuration can be recovered and support can see what the
 * printer was running when a fault happened.
 *
 * A snapshot is taken at start-up, every 10 minutes when the files have
 * changed, and always right before a firmware update or a clean-up replaces
 * or deletes configuration files. Snapshots live outside
 * klipper/klippy/extras/phrozen_dev, so they are kept when the firmware
 * package is replaced. Nothing is sent anywhere.
 *
 *   <root>/index.log                          one line per snapshot or check
 *   <root>/<YYYYmmddTHHMMSSZ>_<reason>/    copies of the .cfg files
 *
 * A snapshot is always saved before a firmware update, even if nothing
 * changed. The oldest snapshot and every pre-update snapshot are kept; of
 * the others, the newest CFG_KEEP.
 */
#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "Global.h"

#define CFG_HOME "/home/" LO_PATH_S
#define CFG_DIR CFG_HOME "/printer_data/config"
#define CFG_KEEP 30
#define CFG_WATCH_SECONDS 600

static const char *const archive_roots[] = {
    CFG_HOME "/hdlDat/cfg_archive",
    CFG_HOME "/.local/share/phrozen/cfg_archive",
};
#define N_ROOTS (sizeof(archive_roots) / sizeof(archive_roots[0]))

static pthread_mutex_t cfg_lock = PTHREAD_MUTEX_INITIALIZER;

static void mkdirs(const char *path)
{
    char dir[512];
    char *p;

    snprintf(dir, sizeof(dir), "%s", path);
    for (p = dir + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(dir, 0755);
            *p = '/';
        }
    }
    mkdir(dir, 0755);
}

static int is_cfg(const struct dirent *e)
{
    size_t n = strlen(e->d_name);
    return e->d_name[0] != '.' && n > 4 && strcmp(e->d_name + n - 4, ".cfg") == 0;
}

static int is_snapshot(const struct dirent *e)
{
    /* 20261223T031500Z_reason */
    return strlen(e->d_name) > 17 && e->d_name[8] == 'T' && e->d_name[15] == 'Z';
}

static int copy_file(const char *src, const char *dst)
{
    char buf[8192];
    size_t n;
    int rc = 0;
    FILE *in = fopen(src, "rb"), *out;

    if (!in)
        return -1;
    out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return -1;
    }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        if (fwrite(buf, 1, n, out) != n) {
            rc = -1;
            break;
        }
    fclose(in);
    if (fclose(out) != 0)
        rc = -1;
    return rc;
}

/* FNV-1a over file names and contents: detects changes, not tampering. */
static uint64_t hash_configs(struct dirent **list, int n)
{
    uint64_t h = 1469598103934665603ULL;
    char path[512], buf[8192];
    size_t got, k;
    int i;

    for (i = 0; i < n; i++) {
        FILE *f;
        const char *s = list[i]->d_name;

        for (; *s; s++)
            h = (h ^ (unsigned char)*s) * 1099511628211ULL;
        snprintf(path, sizeof(path), "%s/%s", CFG_DIR, list[i]->d_name);
        f = fopen(path, "rb");
        if (!f)
            continue;
        while ((got = fread(buf, 1, sizeof(buf), f)) > 0)
            for (k = 0; k < got; k++)
                h = (h ^ (unsigned char)buf[k]) * 1099511628211ULL;
        fclose(f);
    }
    return h;
}

static void remove_dir_flat(const char *dir)
{
    char path[1536];
    struct dirent *e;
    DIR *d = opendir(dir);

    if (!d)
        return;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.')
            continue;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        unlink(path);
    }
    closedir(d);
    rmdir(dir);
}

static int is_protected(const char *name)
{
    return strstr(name, "_pre-update") != NULL;
}

/*
 * Keeps the oldest snapshot (the first configuration seen), every snapshot
 * taken right before a firmware update, and the newest CFG_KEEP of the rest.
 */
static void prune(const char *root)
{
    struct dirent **snaps = NULL;
    char path[1024];
    int n = scandir(root, &snaps, is_snapshot, alphasort);
    int i, others = 0, seen = 0;

    for (i = 1; i < n; i++)
        if (!is_protected(snaps[i]->d_name))
            others++;
    for (i = 0; i < n; i++) {
        if (i > 0 && !is_protected(snaps[i]->d_name)) {
            if (others - seen > CFG_KEEP) {
                snprintf(path, sizeof(path), "%s/%s", root, snaps[i]->d_name);
                remove_dir_flat(path);
            }
            seen++;
        }
        free(snaps[i]);
    }
    free(snaps);
}

static int read_last_hash(const char *root, uint64_t *out)
{
    char path[512];
    unsigned long long v;
    int ok;
    FILE *f;

    snprintf(path, sizeof(path), "%s/last_hash", root);
    f = fopen(path, "r");
    if (!f)
        return 0;
    ok = fscanf(f, "%llx", &v) == 1;
    fclose(f);
    if (ok)
        *out = (uint64_t)v;
    return ok;
}

static void write_line(const char *root, const char *name, const char *mode, const char *line)
{
    char path[512];
    FILE *f;

    snprintf(path, sizeof(path), "%s/%s", root, name);
    f = fopen(path, mode);
    if (!f)
        return;
    fputs(line, f);
    fclose(f);
}

/*
 * Takes a snapshot if the configuration differs from the last one, and
 * always for "pre-update".
 * reason: "boot", "change", "pre-update", "pre-clean".
 */
void cfg_archive_snapshot(const char *reason)
{
    struct dirent **list = NULL;
    char stamp[32], line[256], dir[1024], src[1024], dst[2048];
    time_t now = time(NULL);
    struct tm tm_utc;
    uint64_t h, last;
    size_t r;
    int n, i, k, made;

    pthread_mutex_lock(&cfg_lock);
    n = scandir(CFG_DIR, &list, is_cfg, alphasort);
    if (n < 0) {
        pthread_mutex_unlock(&cfg_lock);
        return;
    }
    h = hash_configs(list, n);
    gmtime_r(&now, &tm_utc);
    strftime(stamp, sizeof(stamp), "%Y%m%dT%H%M%SZ", &tm_utc);

    for (r = 0; r < N_ROOTS; r++) {
        const char *root = archive_roots[r];

        mkdirs(root);
        if (strcmp(reason, "pre-update") != 0 && read_last_hash(root, &last) && last == h) {
            /* Unchanged. Record update/clean-up events anyway. */
            if (strcmp(reason, "change") != 0) {
                snprintf(line, sizeof(line), "%s %s unchanged %016llx\n",
                         stamp, reason, (unsigned long long)h);
                write_line(root, "index.log", "a", line);
            }
            continue;
        }
        /* Never overwrite an existing snapshot (two in the same second). */
        snprintf(dir, sizeof(dir), "%s/%s_%s", root, stamp, reason);
        made = 0;
        for (k = 2; k < 100; k++) {
            if (mkdir(dir, 0755) == 0) {
                made = 1;
                break;
            }
            if (errno != EEXIST)
                break;
            snprintf(dir, sizeof(dir), "%s/%s_%s-%d", root, stamp, reason, k);
        }
        if (!made)
            continue;
        for (i = 0; i < n; i++) {
            snprintf(src, sizeof(src), "%s/%s", CFG_DIR, list[i]->d_name);
            snprintf(dst, sizeof(dst), "%s/%s", dir, list[i]->d_name);
            copy_file(src, dst);
        }
        snprintf(line, sizeof(line), "%016llx\n", (unsigned long long)h);
        write_line(root, "last_hash", "w", line);
        snprintf(line, sizeof(line), "%s %s saved %016llx files=%d\n",
                 stamp, reason, (unsigned long long)h, n);
        write_line(root, "index.log", "a", line);
        prune(root);
    }
    for (i = 0; i < n; i++)
        free(list[i]);
    free(list);
    sync();
    pthread_mutex_unlock(&cfg_lock);
}

/* Copies the first archive (index and snapshots) into dst. Returns files copied. */
int cfg_archive_copy_to(const char *dst)
{
    struct dirent **snaps = NULL;
    struct dirent *e;
    char src[2048], to[2048], sdir[1024], tdir[1024];
    int n, i, count = 0;
    DIR *d;

    pthread_mutex_lock(&cfg_lock);
    mkdirs(dst);
    snprintf(src, sizeof(src), "%s/index.log", archive_roots[0]);
    snprintf(to, sizeof(to), "%s/index.log", dst);
    if (copy_file(src, to) == 0)
        count++;
    n = scandir(archive_roots[0], &snaps, is_snapshot, alphasort);
    for (i = 0; i < n; i++) {
        snprintf(sdir, sizeof(sdir), "%s/%s", archive_roots[0], snaps[i]->d_name);
        snprintf(tdir, sizeof(tdir), "%s/%s", dst, snaps[i]->d_name);
        mkdir(tdir, 0755);
        d = opendir(sdir);
        while (d && (e = readdir(d)) != NULL) {
            if (e->d_name[0] == '.')
                continue;
            snprintf(src, sizeof(src), "%s/%s", sdir, e->d_name);
            snprintf(to, sizeof(to), "%s/%s", tdir, e->d_name);
            if (copy_file(src, to) == 0)
                count++;
        }
        if (d)
            closedir(d);
        free(snaps[i]);
    }
    free(snaps);
    pthread_mutex_unlock(&cfg_lock);
    return count;
}

static void *watch_thread(void *arg)
{
    (void)arg;
    cfg_archive_snapshot("boot");
    for (;;) {
        sleep(CFG_WATCH_SECONDS);
        cfg_archive_snapshot("change");
    }
    return NULL;
}

void cfg_archive_start(void)
{
    pthread_t t;

    if (pthread_create(&t, NULL, watch_thread, NULL) == 0)
        pthread_detach(t);
}
