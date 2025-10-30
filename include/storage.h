#ifndef STORAGE_H
#define STORAGE_H

#include "common.h"

/**
 * Initialize storage system (create directories)
 * @return 0 on success, -1 on failure
 */
int storage_init(void);

/**
 * Get user's directory path
 * @param username Username
 * @param path_out Buffer to store the path
 * @param size Size of buffer
 * @return 0 on success, -1 on failure
 */
int storage_get_user_dir(const char *username, char *path_out, size_t size);

/**
 * Save file to user's directory
 * @param username Username
 * @param filename Filename
 * @param data File data
 * @param size Size of data
 * @return 0 on success, -1 on failure
 */
int storage_save_file(const char *username, const char *filename, 
                      const void *data, size_t size);

/**
 * Load file from user's directory
 * @param username Username
 * @param filename Filename
 * @param data_out Output buffer for file data (allocated by function)
 * @param size_out Output size of data
 * @return 0 on success, -1 on failure
 */
int storage_load_file(const char *username, const char *filename, 
                      void **data_out, size_t *size_out);

/**
 * Delete file from user's directory
 * @param username Username
 * @param filename Filename
 * @return 0 on success, -1 on failure
 */
int storage_delete_file(const char *username, const char *filename);

/**
 * List files in user's directory
 * @param username Username
 * @param files_out Output buffer for file list (allocated by function)
 * @param count_out Number of files
 * @return 0 on success, -1 on failure
 */
int storage_list_files(const char *username, char ***files_out, int *count_out);

/**
 * Create user directory if it doesn't exist
 * @param username Username
 * @return 0 on success, -1 on failure
 */
int storage_create_user_dir(const char *username);

#endif // STORAGE_H


