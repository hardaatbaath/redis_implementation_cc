#include "storage.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct{
    int used;
    char key[MAX_KEY_LEN];
    char value[MAX_VAL_LEN];
    long long expires_at_ms;
} kv_entry;

static kv_entry store[MAX_ENTRIES];

typedef struct{
    int used;
    char key[MAX_KEY_LEN];
    char items[MAX_LIST_ITEM][MAX_VAL_LEN];
    int size;
} list_entry;

static list_entry lists[MAX_LISTS];

long long now_ms(){
    // We need to store time here in this struct for some reason
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) return -1;

    // 1e6 can't be used, it is double in nature
    return (long long) (ts.tv_sec)*1000 + (ts.tv_nsec)/ 1000000LL;
}

int set_value(const char *key, const char *value, long long ttl_ms) {
    if(!key || !value) return -1;
    if(strlen(key) >= MAX_KEY_LEN || strlen(value) >= MAX_VAL_LEN) return -1;

    int free_slot = -1;
    long long expiry_time = -1;

    if (ttl_ms >= 0) {
        long long now = now_ms();
        if (now < 0) return -1;
        expiry_time = now + ttl_ms;
    }

    for (int i = 0; i < MAX_ENTRIES; i++){
        // If existing key, overwrite
        if(store[i].used && strcmp(store[i].key, key) == 0){
            strcpy(store[i].value, value);
            store[i].expires_at_ms = expiry_time;
            return 0;
        }

        // Marking the free slot, not breaking immediately as the key might exist actually
        if(!store[i].used && free_slot == -1) free_slot = i;
    }

    // No Free slot found
    if (free_slot  == -1) return -1;

    store[free_slot].used = 1;
    store[free_slot].expires_at_ms = expiry_time;
    strcpy(store[free_slot].key, key);
    strcpy(store[free_slot].value, value);
    
    return 0;
}

int get_value(const char *key, char *out, size_t out_size){
    if(!key || !out || out_size == 0) return -1;

    for (int i = 0; i < MAX_ENTRIES; i++){
        if(store[i].used && strcmp(store[i].key, key) == 0){
            if(strlen(store[i].value) >= out_size) return -1;
            if((store[i].expires_at_ms >= 0) && (now_ms() >= store[i].expires_at_ms)) {
                store[i].used = 0;
                return -1;
            }
            strcpy(out, store[i].value);
            return 0;
        }
    }
    return -1;
}

int rpush_values(const char *key, const char **values, int num_values){
    if (!key || !values || num_values <= 0) return -1;
    if (strlen(key) >= MAX_KEY_LEN) return -1;

    int free_slot = -1;
    int target = -1;

    // Iterate and find same name or first free slot
    for(int i = 0; i < MAX_LISTS; i++){
        if(lists[i].used && (strcmp(lists[i].key, key) == 0)){
            target = i;
            break;
        }

        if(!lists[i].used && free_slot == -1) free_slot = i;
    }

    // If no target, we use the free slot
    if(target == -1){
        if(free_slot == -1) return -1;
        
        target = free_slot;
        lists[target].used = 1;
        strcpy(lists[target].key, key);
        lists[target].size = 0;
    }

    list_entry *entry = &lists[target];
    for(int j = 0; j < num_values; j++){
        if(!values[j]) return -1;
        if(strlen(values[j]) >= MAX_VAL_LEN) return -1;
        if(entry->size >= MAX_LIST_ITEM) return -1;

        strcpy(entry->items[entry->size], values[j]);
        entry->size++;
    }
    
    return entry->size;
}

int lrange_values(const char *key, int start, int end, const char *out_ptrs[], int max_items){
    if(!key || !out_ptrs || max_items <= 0) return -1;

    // Iterate thrugh all the values
    int target = -1;
    for(int i = 0; i < MAX_LISTS; i++){
        if(lists[i].used && (strcmp(lists[i].key, key) == 0)){
            target = i;
            break;
        }
    }
    if(target == -1) return 0;

    // Size of the list
    int list_length = lists[target].size;
    if(list_length <= 0) return 0;

    // Resolve negative indices from the end of the list (-1 = last element)
    if (start < 0) start += list_length;
    if (end < 0) end += list_length;

    // Clamp the ranges to 0
    if (start < 0) start = 0;
    if (end < 0) return 0;

    // Clamp end to the last valid index (inclusive)
    if (end >= list_length) end = list_length - 1;

    // Empty range cases
    if (start >= list_length || start > end) return 0;

    int pos = 0;
    for(int i = start; i <= end; i++){
        out_ptrs[pos] = lists[target].items[i];
        pos++;
    }
    return pos;
}