#ifndef STORAGE_H
#define STORAGE_H

#include <stddef.h>

#define MAX_KEY_LEN 256
#define MAX_VAL_LEN 1024

// Set value for a key (overwrites if key already exists). Returns 0 on success, -1 on error/full.
int set_value(const char *key, const char *value, long long ttl_ms);

// Get value for a key into `out`. Returns 0 if found, -1 if not found.
int get_value(const char *key, char *out, size_t out_size);

#endif