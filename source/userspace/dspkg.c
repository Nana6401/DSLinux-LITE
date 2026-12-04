// SPDX-License-Identifier: GPL-2.0-only
#define _XOPEN_SOURCE 700
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifndef DSPKG_HOST
#include <sys/statfs.h>
#endif
#include <unistd.h>

#define PATH_SIZE 512
#define NAME_SIZE 32
#define MAX_PACKAGES 12
#define MAX_DEPS 6
#define MAX_FILE (32UL * 1024 * 1024)
#ifndef DSPKG_ROOT
#define DSPKG_ROOT "/linux"
#endif

struct package {
    char name[NAME_SIZE], version[NAME_SIZE], entry[100];
    char depends[MAX_DEPS][NAME_SIZE];
    unsigned dep_count;
    enum { DATA, SHELL, FLAT } type;
};

struct planned {
    struct package info;
    char stage[PATH_SIZE];
    int state, active;
};

static const char *root = DSPKG_ROOT;
static char installed[PATH_SIZE];
static struct planned plan[MAX_PACKAGES];
static unsigned count, order[MAX_PACKAGES], order_count;

static int join(char *out, const char *a, const char *b)
{
    int n = snprintf(out, PATH_SIZE, "%s/%s", a, b);
    return n >= 0 && n < PATH_SIZE ? 0 : -1;
}

static int ident(const char *s)
{
    size_t i;
    if (!*s || strlen(s) >= NAME_SIZE || (*s < 'a' || *s > 'z'))
        return 0;
    for (i = 1; s[i]; ++i)
        if (!strchr("abcdefghijklmnopqrstuvwxyz0123456789-", s[i]))
            return 0;
    return 1;
}

static int relative_path(const char *s)
{
    const char *p;
    const char *component = s;
    if (!*s)
        return 0;
    for (p = s; ; ++p) {
        if (*p == '/' || !*p) {
            if (p == component ||
                (p - component == 1 && *component == '.') ||
                (p - component == 2 && component[0] == '.' && component[1] == '.'))
                return 0;
            if (!*p)
                return 1;
            component = p + 1;
        } else if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.", *p)) {
            return 0;
        }
    }
}

static int manifest(char *text, struct package *pkg)
{
    unsigned seen = 0;
    char *save, *line = strtok_r(text, "\n", &save);
    memset(pkg, 0, sizeof(*pkg));
    for (; line; line = strtok_r(NULL, "\n", &save)) {
        char *value = strchr(line, '=');
        unsigned field;
        if (!value)
            return -1;
        *value++ = 0;
        if (!strcmp(line, "name") && ident(value)) {
            field = 1;
            strcpy(pkg->name, value);
        } else if (!strcmp(line, "version") && *value &&
                   strlen(value) < NAME_SIZE &&
                   strspn(value, "0123456789.") == strlen(value) &&
                   value[0] != '.' && value[strlen(value) - 1] != '.' &&
                   !strstr(value, "..")) {
            field = 2;
            strcpy(pkg->version, value);
        } else if (!strcmp(line, "type")) {
            field = 4;
            if (!strcmp(value, "data"))
                pkg->type = DATA;
            else if (!strcmp(value, "shell"))
                pkg->type = SHELL;
            else if (!strcmp(value, "flat"))
                pkg->type = FLAT;
            else
                return -1;
        } else if (!strcmp(line, "entry") && relative_path(value) &&
                   strlen(value) < sizeof(pkg->entry)) {
            field = 8;
            strcpy(pkg->entry, value);
        } else if (!strcmp(line, "depends")) {
            char *dep_save, *dep = strtok_r(value, " ", &dep_save);
            field = 16;
            for (; dep; dep = strtok_r(NULL, " ", &dep_save)) {
                if (!ident(dep) || pkg->dep_count == MAX_DEPS)
                    return -1;
                strcpy(pkg->depends[pkg->dep_count++], dep);
            }
        } else {
            return -1;
        }
        if (seen & field)
            return -1;
        seen |= field;
    }
    return (seen & 7) == 7 && (pkg->type == DATA) == !pkg->entry[0] ? 0 : -1;
}

static int octal(const unsigned char *str, size_t width, unsigned long *out)
{
    unsigned long n = 0;
    unsigned digits = 0;
    while (width && *str == ' ') {
        ++str;
        --width;
    }
    while (width && *str >= '0' && *str <= '7') {
        if (n > MAX_FILE / 8)
            return -1;
        n = n * 8 + *str++ - '0';
        --width;
        ++digits;
    }
    while (width--) {
        if (*str != 0 && *str != ' ')
            return -1;
        ++str;
    }
    *out = n;
    return digits && n <= MAX_FILE ? 0 : -1;
}

/* Return 1 for the two required zero end blocks, 0 for an entry. */
static int header(FILE *file, char *path, unsigned long *size)
{
    unsigned char raw[512];
    unsigned long checksum, sum = 0;
    unsigned i;
    if (fread(raw, 1, sizeof(raw), file) != sizeof(raw))
        return -1;
    for (i = 0; i < sizeof(raw); ++i)
        sum += raw[i];
    if (!sum) {
        if (fread(raw, 1, sizeof(raw), file) != sizeof(raw))
            return -1;
        for (i = 0; i < sizeof(raw); ++i)
            if (raw[i])
                return -1;
        return 1;
    }
    if (memcmp(raw + 257, "ustar\0" "00", 8) ||
        (raw[156] != '0' && raw[156] != 0) || raw[345] ||
        !memchr(raw, 0, 100) || !relative_path((char *)raw) ||
        octal(raw + 124, 12, size) || octal(raw + 148, 8, &checksum))
        return -1;
    for (i = 148; i < 156; ++i)
        sum += 32 - raw[i];
    if (sum != checksum)
        return -1;
    strcpy(path, (char *)raw);
    return 0;
}

static int padding(FILE *file, unsigned long size)
{
    unsigned i, pad = (512 - (size & 511)) & 511;
    for (i = 0; i < pad; ++i)
        if (fgetc(file) != 0)
            return -1;
    return 0;
}

static FILE *archive(const char *name)
{
    char path[PATH_SIZE], packages[PATH_SIZE], filename[NAME_SIZE + 4];
    snprintf(filename, sizeof(filename), "%s.tar", name);
    if (join(packages, root, "Packages") || join(path, packages, filename))
        return NULL;
    return fopen(path, "rb");
}

static int read_info(FILE *file, struct package *pkg, char *raw, size_t *raw_len)
{
    char path[100], copy[1024];
    unsigned long size;
    if (header(file, path, &size) || strcmp(path, "package.ini") ||
        !size || size >= sizeof(copy) || fread(raw, 1, size, file) != size ||
        memchr(raw, 0, size) || padding(file, size))
        return -1;
    memcpy(copy, raw, size);
    copy[size] = 0;
    *raw_len = size;
    return manifest(copy, pkg);
}

static int directory(const char *path)
{
    struct stat status;
    if (!mkdir(path, 0755))
        return 0;
    if (errno == EEXIST && !lstat(path, &status) && S_ISDIR(status.st_mode))
        return 0;
    return -1;
}

static int parents(char *path, size_t base)
{
    char *p;
    for (p = path + base + 1; *p; ++p) {
        int result;
        if (*p != '/')
            continue;
        *p = 0;
        result = directory(path);
        *p = '/';
        if (result)
            return -1;
    }
    return 0;
}

static FILE *new_file(const char *path)
{
    FILE *f;
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0755);
    if (fd < 0)
        return NULL;
    f = fdopen(fd, "wb");
    if (!f)
        close(fd);
    return f;
}

static void remove_stage(const char *path)
{
    DIR *dir = opendir(path);
    struct dirent *entry;
    char child[PATH_SIZE];
    if (!dir)
        return;
    while ((entry = readdir(dir))) {
        struct stat status;
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..") ||
            join(child, path, entry->d_name) || lstat(child, &status))
            continue;
        if (S_ISDIR(status.st_mode))
            remove_stage(child);
        else
            unlink(child);
    }
    closedir(dir);
    rmdir(path);
}

static int extract(struct planned *item)
{
    char raw[1024], path[PATH_SIZE], name[100], buffer[1024];
    struct package info;
    struct stat status;
    size_t length;
    unsigned long size, total = 0;
    int state, result = -1;
    FILE *in = archive(item->info.name), *out = NULL;

    if (!in)
        return -1;
    if (read_info(in, &info, raw, &length) ||
        memcmp(&info, &item->info, sizeof(info)))
        goto done;
    if (join(item->stage, installed, ".stage-XXXXXX") || !mkdtemp(item->stage)) {
        item->stage[0] = 0;
        goto done;
    }
    if (join(path, item->stage, "package.ini") || !(out = new_file(path)))
        goto done;
    if (fwrite(raw, 1, length, out) != length)
        goto done;
    state = fclose(out);
    out = NULL;
    if (state)
        goto done;
    while (!(state = header(in, name, &size))) {
        unsigned long remaining = size;
        if (size > MAX_FILE - total || join(path, item->stage, name) ||
            parents(path, strlen(item->stage)) || !(out = new_file(path)))
            goto done;
        total += size;
        while (remaining) {
            size_t chunk = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
            if (fread(buffer, 1, chunk, in) != chunk ||
                fwrite(buffer, 1, chunk, out) != chunk)
                goto done;
            remaining -= chunk;
        }
        state = fclose(out);
        out = NULL;
        if (state || padding(in, size))
            goto done;
    }
    if (state != 1)
        goto done;
    while ((state = fgetc(in)) != EOF)
        if (state)
            goto done;
    if (ferror(in))
        goto done;
    if (info.entry[0] &&
        (join(path, item->stage, info.entry) || lstat(path, &status) ||
         !S_ISREG(status.st_mode)))
        goto done;
    result = 0;
done:
    if (out)
        fclose(out);
    fclose(in);
    return result;
}

static int installed_info(const char *name, struct package *pkg)
{
    char location[PATH_SIZE], path[PATH_SIZE], buf[1024];
    size_t n;
    int result;
    FILE *f;
    if (join(location, installed, name) || join(path, location, "package.ini"))
        return -1;
    f = fopen(path, "rb");
    if (!f)
        return errno == ENOENT ? 1 : -1;
    n = fread(buf, 1, sizeof(buf), f);
    result = ferror(f);
    fclose(f);
    if (result || n == sizeof(buf) || memchr(buf, 0, n))
        return -1;
    buf[n] = 0;
    return !manifest(buf, pkg) && !strcmp(pkg->name, name) ? 0 : -1;
}

static int resolve(const char *name)
{
    unsigned i;
    int found;
    struct planned *item;
    struct package current;
    char raw[1024];
    size_t length;
    FILE *f;
    for (i = 0; i < count; ++i)
        if (!strcmp(plan[i].info.name, name)) {
            if (plan[i].state == 2)
                return 0;
            fprintf(stderr, "dspkg: dependency cycle at %s\n", name);
            return -1;
        }
    found = installed_info(name, &current);
    if (found < 0 || count == MAX_PACKAGES)
        return -1;
    i = count++;
    item = &plan[i];
    item->state = 1;
    if (!found) {
        item->info = current;
    } else {
        f = archive(name);
        if (!f) {
            fprintf(stderr, "dspkg: missing Packages/%s.tar\n", name);
            return -1;
        }
        found = read_info(f, &item->info, raw, &length);
        fclose(f);
        if (found || strcmp(item->info.name, name)) {
            fprintf(stderr, "dspkg: invalid manifest in %s.tar\n", name);
            return -1;
        }
        item->active = 1;
    }
    for (unsigned dep = 0; dep < item->info.dep_count; ++dep)
        if (resolve(item->info.depends[dep]))
            return -1;
    item->state = 2;
    if (item->active)
        order[order_count++] = i;
    return 0;
}

static int install(const char *name)
{
    char path[PATH_SIZE], lock[PATH_SIZE];
    unsigned i, published = 0;
    int result = 1;

    if (directory(installed) || join(lock, installed, ".dspkg-lock") ||
        mkdir(lock, 0755)) {
        fprintf(stderr, "dspkg: cannot lock Installed; check the SD card or an interrupted install\n");
        return 1;
    }
    if (resolve(name))
        goto done;
    for (i = 0; i < order_count; ++i) {
        struct planned *item = &plan[order[i]];
        if (extract(item)) {
            fprintf(stderr, "dspkg: could not safely extract %s.tar\n", item->info.name);
            goto done;
        }
    }
    for (i = 0; i < order_count; ++i) {
        struct planned *item = &plan[order[i]];
        struct stat status;
        if (join(path, installed, item->info.name) ||
            !lstat(path, &status) || errno != ENOENT || rename(item->stage, path)) {
            fprintf(stderr, "dspkg: could not activate %s\n", item->info.name);
            goto done;
        }
        item->stage[0] = 0;
        ++published;
    }
    printf("%s: %s\n", name, order_count ? "installed" : "already installed");
    result = 0;
done:
    if (result)
        while (published--) {
            const struct planned *item = &plan[order[published]];
            if (!join(path, installed, item->info.name))
                remove_stage(path);
        }
    for (i = 0; i < order_count; ++i) {
        const struct planned *item = &plan[order[i]];
        if (item->stage[0])
            remove_stage(item->stage);
    }
    rmdir(lock);
    if (result)
        fprintf(stderr, "dspkg: installation failed\n");
    return result;
}

static int run(const char *name, int argc, char **argv)
{
    struct package info, dependency;
    char local[PATH_SIZE], entry[PATH_SIZE];
    char **args;
    unsigned i;
    if (installed_info(name, &info) || info.type == DATA ||
        join(local, installed, name) || join(entry, local, info.entry)) {
        fprintf(stderr, "dspkg: no installed app named %s\n", name);
        return 1;
    }
    for (i = 0; i < info.dep_count; ++i)
        if (installed_info(info.depends[i], &dependency)) {
            fprintf(stderr, "dspkg: installed dependency missing: %s\n", info.depends[i]);
            return 1;
        }
    if (setenv("DSPKG_PACKAGE", local, 1) || setenv("DSPKG_INSTALLED", installed, 1))
        return 1;
    args = calloc(argc + 3, sizeof(*args));
    if (!args)
        return 1;
    i = 0;
    if (info.type == SHELL)
        args[i++] = "/bin/sh";
    args[i++] = entry;
    memcpy(args + i, argv, argc * sizeof(*argv));
    execv(args[0], args);
    perror("dspkg: launch");
    return 1;
}

int main(int argc, char **argv)
{
#ifndef DSPKG_HOST
    struct statfs fs;
#else
    const char *test_root = getenv("DSPKG_ROOT");
    if (test_root && *test_root)
        root = test_root;
#endif
    if (argc < 3 || !ident(argv[2]) ||
        (strcmp(argv[1], "run") && (strcmp(argv[1], "install") || argc != 3))) {
        fputs("Usage: dspkg install NAME | dspkg run NAME [ARG ...]\n", stderr);
        return 1;
    }
#ifndef DSPKG_HOST
    if (statfs(root, &fs) || fs.f_type != 0x4d44) {
        fputs("dspkg: mount a writable microSD before using packages\n", stderr);
        return 1;
    }
#endif
    if (join(installed, root, "Installed"))
        return 1;
    if (!strcmp(argv[1], "install"))
        return install(argv[2]);
    return run(argv[2], argc - 3, argv + 3);
}
