#include "../include/storage.h"
#include "../include/utils.h"
#include <dirent.h>
#include <sys/stat.h>

int storage_init(void) {
    // Create main server data directory
    if (utils_mkdir_recursive(SERVER_DATA_DIR) != 0 && errno != EEXIST) {
        LOG_ERROR("Failed to create server data directory: %s", strerror(errno));
        return -1;
    }

    // Create users directory
    if (utils_mkdir_recursive(USERS_DIR) != 0 && errno != EEXIST) {
        LOG_ERROR("Failed to create users directory: %s", strerror(errno));
        return -1;
    }

    LOG_INFO("Storage system initialized");
    return 0;
}

int storage_get_user_dir(const char *username, char *path_out, size_t size) {
    if (!username || !path_out) {
        return -1;
    }

    snprintf(path_out, size, "%s/%s", USERS_DIR, username);
    return 0;
}

int storage_create_user_dir(const char *username) {
    char user_dir[MAX_PATH];
    
    if (storage_get_user_dir(username, user_dir, sizeof(user_dir)) != 0) {
        return -1;
    }

    if (utils_mkdir_recursive(user_dir) != 0 && errno != EEXIST) {
        LOG_ERROR("Failed to create user directory for %s: %s", 
                  username, strerror(errno));
        return -1;
    }

    LOG_INFO("User directory created: %s", user_dir);
    return 0;
}

int storage_save_file(const char *username, const char *filename,
                      const void *data, size_t size) {
    if (!username || !filename || !data) {
        LOG_ERROR("Invalid parameters for save_file");
        return -1;
    }

    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s/%s", USERS_DIR, username, filename);

    FILE *fp = fopen(filepath, "wb");
    if (!fp) {
        LOG_ERROR("Failed to open file for writing: %s", filepath);
        return -1;
    }

    size_t written = fwrite(data, 1, size, fp);
    fclose(fp);

    if (written != size) {
        LOG_ERROR("Failed to write complete file: %s", filepath);
        return -1;
    }

    LOG_INFO("File saved: %s (%zu bytes)", filepath, size);
    return 0;
}

int storage_load_file(const char *username, const char *filename,
                      void **data_out, size_t *size_out) {
    if (!username || !filename || !data_out || !size_out) {
        LOG_ERROR("Invalid parameters for load_file");
        return -1;
    }

    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s/%s", USERS_DIR, username, filename);

    FILE *fp = fopen(filepath, "rb");
    if (!fp) {
        LOG_ERROR("Failed to open file for reading: %s", filepath);
        return -1;
    }

    // Get file size
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (file_size < 0) {
        LOG_ERROR("Failed to get file size: %s", filepath);
        fclose(fp);
        return -1;
    }

    // Allocate buffer
    void *buffer = malloc(file_size);
    if (!buffer) {
        LOG_ERROR("Failed to allocate memory for file: %s", filepath);
        fclose(fp);
        return -1;
    }

    // Read file
    size_t read_bytes = fread(buffer, 1, file_size, fp);
    fclose(fp);

    if ((long)read_bytes != file_size) {
        LOG_ERROR("Failed to read complete file: %s", filepath);
        free(buffer);
        return -1;
    }

    *data_out = buffer;
    *size_out = file_size;

    LOG_INFO("File loaded: %s (%zu bytes)", filepath, (size_t)file_size);
    return 0;
}

int storage_delete_file(const char *username, const char *filename) {
    if (!username || !filename) {
        LOG_ERROR("Invalid parameters for delete_file");
        return -1;
    }

    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s/%s", USERS_DIR, username, filename);

    if (remove(filepath) != 0) {
        LOG_ERROR("Failed to delete file: %s", filepath);
        return -1;
    }

    LOG_INFO("File deleted: %s", filepath);
    return 0;
}

int storage_list_files(const char *username, char ***files_out, int *count_out) {
    if (!username || !files_out || !count_out) {
        LOG_ERROR("Invalid parameters for list_files");
        return -1;
    }

    char user_dir[MAX_PATH];
    if (storage_get_user_dir(username, user_dir, sizeof(user_dir)) != 0) {
        return -1;
    }

    DIR *dir = opendir(user_dir);
    if (!dir) {
        LOG_ERROR("Failed to open directory: %s", user_dir);
        *files_out = NULL;
        *count_out = 0;
        return 0;  // Empty directory is not an error
    }

    // Count files first
    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] != '.') {  // Skip hidden files
            count++;
        }
    }

    if (count == 0) {
        closedir(dir);
        *files_out = NULL;
        *count_out = 0;
        return 0;
    }

    // Allocate array
    char **files = (char**)malloc(sizeof(char*) * count);
    if (!files) {
        closedir(dir);
        LOG_ERROR("Failed to allocate memory for file list");
        return -1;
    }

    // Read files again
    rewinddir(dir);
    int i = 0;
    while ((entry = readdir(dir)) != NULL && i < count) {
        if (entry->d_name[0] != '.') {
            files[i] = strdup(entry->d_name);
            if (!files[i]) {
                // Cleanup on error
                for (int j = 0; j < i; j++) {
                    free(files[j]);
                }
                free(files);
                closedir(dir);
                return -1;
            }
            i++;
        }
    }

    closedir(dir);
    *files_out = files;
    *count_out = i;

    LOG_INFO("Listed %d files for user %s", i, username);
    return 0;
}

