#include "storage.h"
#include <stdlib.h>
#include <string.h>

#define MAX_ENTRIES 1024

typedef struct  {
    int used;
    char key[MAX_KEY_LEN];
    char value[MAX_VAL_LEN];
} kv_entry;

static kv_entry store[MAX_ENTRIES];

int set_value(const char *key, const char *value) {
    if(!key || !value) return -1;
    if(strlen(key) >= MAX_KEY_LEN || strlen(value) >= MAX_VAL_LEN) return -1;

    int free_slot = -1;

    for (int i = 0; i < MAX_ENTRIES; i++){

        // If existing key, overwrite
        if(store[i].used && strcmp(store[i].key, key) == 0){
            strcpy(store[i].value, value);
            return 0;
        }

        // Marking the free slot, not breaking immediately as the key might exist actually
        if(!store[i].used && free_slot == -1) free_slot = i;
    }

    // No Free slot found
    if (free_slot  == -1) return -1;

    store[free_slot].used = 1;
    strcpy(store[free_slot].key, key);
    strcpy(store[free_slot].value, value);
    return 0;
}

int get_value(const char *key, char *out, size_t out_size){
    if(!key || !out || out_size == 0) return -1;

    for (int i = 0; i < MAX_ENTRIES; i++){
        if(store[i].used && strcmp(store[i].key, key) == 0){
            if(strlen(store[i].value) >= out_size) return -1;
            strcpy(out, store[i].value);
            return 0;
        }
    }
    return -1;
}