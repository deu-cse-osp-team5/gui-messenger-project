#include <crypt.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "server.h"

static pthread_mutex_t users_lock = PTHREAD_MUTEX_INITIALIZER;
static char users_path[PATH_MAX + 16];

void users_init(const char *data_dir)
{
    snprintf(users_path, sizeof(users_path), "%s/users.txt", data_dir);
}

static bool valid_password(const char *s)
{
    size_t len = strlen(s);
    return len >= 4 && len <= MSG_PASSWORD_MAX;
}

static bool find_user_locked(const char *name, char *hash, size_t size)
{
    FILE *fp = fopen(users_path, "r");
    char line[512];
    bool found = false;

    if (fp == NULL)
        return false;
    while (!found && fgets(line, sizeof(line), fp) != NULL) {
        char *colon = strchr(line, ':');
        if (colon == NULL)
            continue;
        *colon = '\0';
        if (strcmp(line, name) == 0) {
            colon[1 + strcspn(colon + 1, "\r\n")] = '\0';
            snprintf(hash, size, "%s", colon + 1);
            found = true;
        }
    }
    fclose(fp);
    return found;
}

static bool hash_password(const char *password, const char *setting, char *out, size_t size)
{
    struct crypt_data *data = calloc(1, sizeof(*data));
    char *salt = NULL, *hashed;
    bool ok = false;

    if (data == NULL)
        return false;
    if (setting == NULL)
        setting = salt = crypt_gensalt_ra(NULL, 0, NULL, 0);
    if (setting != NULL) {
        hashed = crypt_r(password, setting, data);
        if (hashed != NULL && hashed[0] != '*') {
            snprintf(out, size, "%s", hashed);
            ok = true;
        }
    }
    free(salt);
    free(data);
    return ok;
}

const char *register_user(const char *name, const char *password)
{
    char hash[256], existing[256];
    const char *error = NULL;

    if (!valid_name(name))
        return "user name must be 1-16 letters, digits, _ or -";
    if (!valid_password(password))
        return "password must be 4-64 characters";
    if (!hash_password(password, NULL, hash, sizeof(hash)))
        return "cannot hash password";

    pthread_mutex_lock(&users_lock);
    if (find_user_locked(name, existing, sizeof(existing))) {
        error = "user already exists";
    } else {
        int fd = open(users_path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
        char line[300];
        int n = snprintf(line, sizeof(line), "%s:%s\n", name, hash);
        if (fd < 0 || write_all(fd, line, (size_t)n) < 0)
            error = "cannot save user";
        if (fd >= 0)
            close(fd);
    }
    pthread_mutex_unlock(&users_lock);
    return error;
}

bool check_password(const char *name, const char *password)
{
    char stored[256], hashed[256];
    bool found;

    pthread_mutex_lock(&users_lock);
    found = find_user_locked(name, stored, sizeof(stored));
    pthread_mutex_unlock(&users_lock);
    return found && hash_password(password, stored, hashed, sizeof(hashed)) &&
           strcmp(stored, hashed) == 0;
}
