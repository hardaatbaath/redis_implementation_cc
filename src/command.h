#ifndef COMMAND_H
#define COMMAND_H

#include <stddef.h>
#include <sys/types.h>

// Reads raw RESP input of length `len` and writes the RESP response into `out`.
// Returns the number of bytes written to `out`, or -1 if unrecognised/invalid.
ssize_t handle_command(const char *input, size_t len, char *out, size_t out_size);

#endif