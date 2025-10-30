#include "../include/utils.h"
#include <sys/stat.h>
#include <sys/types.h>
#include <ctype.h>

#ifdef _WIN32
#include <direct.h>
#endif

int utils_mkdir_recursive(const char *path) {
    char tmp[MAX_PATH];
    char *p = NULL;
    size_t len;

    snprintf(tmp, sizeof(tmp), "%s", path);
    len = strlen(tmp);
    
    if (tmp[len - 1] == '/' || tmp[len - 1] == '\\') {
        tmp[len - 1] = 0;
    }

    for (p = tmp + 1; *p; p++) {
        if (*p == '/' || *p == '\\') {
            *p = 0;
            #ifdef _WIN32
            _mkdir(tmp);
            #else
            mkdir(tmp, 0755);
            #endif
            *p = '/';
        }
    }
    
    #ifdef _WIN32
    return _mkdir(tmp);
    #else
    return mkdir(tmp, 0755);
    #endif
}

bool utils_file_exists(const char *path) {
    #ifdef _WIN32
    struct _stat buffer;
    return (_stat(path, &buffer) == 0);
    #else
    struct stat buffer;
    return (stat(path, &buffer) == 0);
    #endif
}

char* utils_get_timestamp(char *buffer, size_t size) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    
    if (tm_info && buffer) {
        strftime(buffer, size, "%Y-%m-%d %H:%M:%S", tm_info);
        return buffer;
    }
    
    return NULL;
}

char* utils_trim(char *str) {
    if (!str) {
        return NULL;
    }

    // Trim leading whitespace
    while (isspace((unsigned char)*str)) {
        str++;
    }

    if (*str == 0) {
        return str;
    }

    // Trim trailing whitespace
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) {
        end--;
    }
    
    end[1] = '\0';
    return str;
}

char* utils_safe_strcpy(char *dest, const char *src, size_t size) {
    if (!dest || !src || size == 0) {
        return dest;
    }

    strncpy(dest, src, size - 1);
    dest[size - 1] = '\0';
    return dest;
}

