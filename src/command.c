#include "command.h"
#include <stdio.h>
#include <strings.h>
#include <string.h>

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
	return -1;
}