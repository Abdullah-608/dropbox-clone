#ifndef UTILS_H
#define UTILS_H

#include "common.h"

/**
 * Create directory if it doesn't exist (recursive)
 * @param path Directory path
 * @return 0 on success, -1 on failure
 */
int utils_mkdir_recursive(const char *path);

/**
 * Check if file exists
 * @param path File path
 * @return true if file exists, false otherwise
 */
bool utils_file_exists(const char *path);

/**
 * Get current timestamp string
 * @param buffer Buffer to store timestamp
 * @param size Size of buffer
 * @return Pointer to buffer or NULL on failure
 */
char* utils_get_timestamp(char *buffer, size_t size);

/**
 * Trim whitespace from string (in place)
 * @param str String to trim
 * @return Pointer to trimmed string
 */
char* utils_trim(char *str);

/**
 * Safe string copy with null termination guarantee
 * @param dest Destination buffer
 * @param src Source string
 * @param size Size of destination buffer
 * @return Pointer to destination
 */
char* utils_safe_strcpy(char *dest, const char *src, size_t size);

#endif // UTILS_H


