#include "command.h"
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <string.h>
#include "storage.h"

// First, how does the RESP Array look like ?
// We use /r/n as the escape characters between the values
// The first number tells the number of outputs
// The subsequent inputs are the length of an output and then the output
// Like *2\r\n$4\r\nECHO\r\n$3\r\nhey\r\n. This is the RESP encoding of ["ECHO", "hey"]. 

// Finds the start of the next line after "/r/n", or NULL if not found.
static const char *next_line(const char *p, const char *end){
    while(p + 1 < end){
        if(p[0] == '\r' && p[1] == '\n') return p+2;
        p++;
    }
    return NULL;
}

// Extracts a "\r\n"-terminated token into `dst` (up to `dst_size - 1` bytes).
// Advances `*cursor` past the trailing "\r\n". Returns 0 on success, -1 on failure.
static int read_token(const char ** cursor, const char *end, char *dst, size_t dst_size){
    const char *p = *cursor;
    const char *line_end = p;

    while(line_end  +1 < end && !(line_end[0] == '\r' && line_end[1] == '\n')) line_end++;

    // In this case, the input is flawed
    if(line_end + 1 >= end) return -1;

    size_t token_len = (size_t) (line_end - p);

    // The total output length is more than the allowed length
    if (token_len >= dst_size) return -1;

    memcpy(dst, p, token_len);
    dst[token_len] = '\0';
    *cursor = line_end + 2;
    return 0;
}

// Handle the command
ssize_t handle_command(const char *input, size_t len, char *out, size_t out_size){
    if(!input || len == 0|| !out || out_size == 0) return -1;

    const char *end = input + len;
    const char *p = input;

    // Expect the start to be *
    if(*p != '*') return -1;

    // Get the args in the input
    int argc = 0;
    if (sscanf(p + 1, "%d", &argc) != 1 || argc <= 0) return -1;

    p = next_line(p, end);
	if (!p) return -1;

	// Check if the request has a command or not
	if (*p != '$') return -1;
	
	p = next_line(p, end);
	if (!p) return -1;

	char cmd[64];
	if(read_token(&p, end, cmd, sizeof(cmd)) != 0) return -1;

	// PING command
	if (strcasecmp(cmd, "PING") == 0) {
			const char *pong = "+PONG\r\n";
			size_t n = strlen(pong);
			if (n >= out_size) return -1;
			memcpy(out, pong, n);
			return (ssize_t)n;
		}

	// ECHO only works if we have a string as well in the input
	if(strcasecmp(cmd, "ECHO") == 0 && argc >= 2){
	    if(!p || *p != '$') return -1;
		p = next_line(p, end);
		if (!p) return -1;

		char arg[1024];
		if(read_token(&p, end, arg, sizeof(arg)) != 0) return -1;

		// Format as RESP bulk string: $<len>\r\n<arg>\r\n
		int written = snprintf(out, out_size, "$%zu\r\n%s\r\n", strlen(arg), arg);
		if (written < 0 || (size_t)written >= out_size) return -1;
		return (ssize_t) written;
	}

	// SET command
	if(strcasecmp(cmd, "SET") == 0 && argc >= 3){
	    if(!p || *p != '$') return -1;
		// Clear the nonsense away
		p = next_line(p, end);
		if (!p) return -1;

		// Get the value for key
		char key[MAX_KEY_LEN];
		if(read_token(&p, end, key, sizeof(key)) != 0) return -1;

		if(!p || *p != '$') return -1;
		// Clear the nonsense away
		p = next_line(p, end);
		if (!p) return -1;

		// Get the value for value
		char value[MAX_VAL_LEN];
		if(read_token(&p, end, value, sizeof(value)) != 0) return -1;

		// Get the time for the users
		long long expiry_time = -1;
		if(argc >= 5){
            if(!p || *p != '$') return -1;
            // Clear the nonsense away
            p = next_line(p, end);
            if (!p) return -1;

            // Get the command type
            char expiry[1024];
            if(read_token(&p, end, expiry, sizeof(expiry)) != 0) return -1;

            if(!p || *p != '$') return -1;
            // Clear the nonsense away
            p = next_line(p, end);
            if (!p) return -1;

            // Get the command value
            char time[1024];
            if(read_token(&p, end, time, sizeof(time)) != 0) return -1;

            // atoi is for int, atoll is for long long
            if(strcasecmp(expiry, "EX") == 0) expiry_time = atoll(time) * 1000ll;
            else if(strcasecmp(expiry, "PX") == 0) expiry_time = atoll(time);
            else expiry_time = -1;
		}

		if(set_value(key, value,expiry_time) == 0){

		    // There is no special reason to not use `snprintf`, 
			// Generally it is used for variable length
            const char *resp = "+OK\r\n";
			size_t resp_len = strlen(resp); // passing the pointer to strlen ensures that the complete string is measured, which is not true if we sent *resp, which would just measure the length of the first character, in this case it is '+'

			// Copy the response to output buffer
			if (resp_len >= out_size) return -1;
			memcpy(out, resp, resp_len);
			return (ssize_t)resp_len;
		}
		return -1;
	}

	// GET command
	if(strcasecmp(cmd, "GET") == 0 && argc >= 2){
        if(!p || *p != '$') return -1;
        // Clean up the garbage
        p = next_line(p, end);
        if (!p) return -1;
        
        char key[MAX_KEY_LEN];
        if(read_token(&p, end, key, sizeof(key)) != 0) return -1;

        char value[MAX_VAL_LEN];
        
        if(get_value(key, value, sizeof(value)) == 0){
            int written = snprintf(out, out_size, "$%zu\r\n%s\r\n", strlen(value), value);
			if (written < 0 || (size_t)written >= out_size) return -1;
			return (ssize_t) written;
        }

        else{
            const char *nil_resp = "$-1\r\n";
			size_t resp_len = strlen(nil_resp);

			// Copy the response to output buffer
			if (resp_len >= out_size) return -1;
			memcpy(out, nil_resp, resp_len);
			return (ssize_t)resp_len;
        }
	}

	// RPUSH command
	if(strcasecmp(cmd, "RPUSH") == 0 && argc >= 3){
        if(!p || *p != '$') return -1;
        p = next_line(p, end);
        if (!p) return -1;

        char key[MAX_KEY_LEN];
        if(read_token(&p, end, key, sizeof(key)) != 0) return -1;
        
        char values[MAX_LIST_ITEM][MAX_VAL_LEN];
        const char *ptrs[MAX_LIST_ITEM];

        int elem_count = argc - 2;
        if (elem_count <= 0 || elem_count > MAX_LIST_ITEM) return -1;

        for(int i = 0; i < elem_count; i++){
            if(!p || *p != '$') return -1;
            p = next_line(p, end);
            if (!p) return -1;
            
            if(read_token(&p, end, values[i], sizeof(values[i])) != 0) return -1;
            ptrs[i] = values[i];
        }

        int new_length = rpush_values(key, ptrs, elem_count);
        if(new_length <= 0) return -1;

        int written = snprintf(out, out_size, ":%d\r\n", new_length);
        if(written < 0 || (size_t) written >= out_size) return -1;

        return (ssize_t) written;
	}

	// LRANGE command
	if(strcasecmp(cmd, "LRANGE") == 0 && argc >= 4){
        if(!p || *p != '$') return -1;
        p = next_line(p, end);
        if (!p) return -1;

        char key[MAX_KEY_LEN];
        if(read_token(&p, end, key, sizeof(key)) != 0) return -1;

        if(!p || *p != '$') return -1;
        p = next_line(p, end);
        if (!p) return -1;

        // Start number
        char start_buf[32];
        if(read_token(&p, end, start_buf, sizeof(start_buf)) != 0) return -1;
        int start = atoi(start_buf);

        if(!p || *p != '$') return -1;
        p = next_line(p, end);
        if (!p) return -1;

        // End number 
        char stop_buf[32];
        if(read_token(&p, end, stop_buf, sizeof(stop_buf)) != 0) return -1;
        int stop = atoi(stop_buf);

        // The output pointers list
        const char *out_ptrs[MAX_LIST_ITEM];
        int count = lrange_values(key, start, stop, out_ptrs, MAX_LIST_ITEM);
        if (count < 0) return -1;

        // We use pos to track the location in the output buffer
        int pos = 0;
        int n = snprintf(out + pos, out_size - pos, "*%d\r\n", count); // where 'n' is written chars
        if(n < 0 || (size_t)n >= out_size - pos) return -1;
        pos += (size_t) n;

        for(int i = 0; i < count; i++){
            size_t item_len = strlen(out_ptrs[i]);
            int n = snprintf(out + pos, out_size - pos, "$%zu\r\n%s\r\n", item_len, out_ptrs[i]); // where 'n' is written chars
            if(n < 0 || (size_t)n >= out_size - pos) return -1;
            pos += (size_t) n;
        }
        return (ssize_t) pos;
	}
	
	return -1;
}