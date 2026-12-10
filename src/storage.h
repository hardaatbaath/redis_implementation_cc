#ifndef STORAGE_H
#define STORAGE_H

#include <stddef.h>

#define MAX_KEY_LEN 256
#define MAX_VAL_LEN 1024
#define MAX_ENTRIES 1024
#define MAX_LISTS 1024
#define MAX_LIST_ITEM 1024

// Set value for a key (overwrites if key already exists). Returns 0 on success, -1 on error/full.
int set_value(const char *key, const char *value, long long ttl_ms);

// Get value for a key into `out`. Returns 0 if found, -1 if not found.
int get_value(const char *key, char *out, size_t out_size);

// Set values for lists, Append `num_values` elements to list `key` (creates list if absent).
int rpush_values(const char *key, const char *values[], int num_values);

// Get list of values for a list of indexes, can be +ve or negative
int lrange_values(const char *key, int start, int end, const char *out_ptrs[], int max_items);

#endif