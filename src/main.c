#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <poll.h>
#include "command.h"

#define BUFFER_SIZE 1024
#define MAX_FDS 64

char buffer[BUFFER_SIZE];
char response[BUFFER_SIZE*2];

int main() {
	// Disable output buffering
	setbuf(stdout, NULL);
	setbuf(stderr, NULL);
	
	// You can use print statements as follows for debugging, they'll be visible when running tests.
	printf("Logs from your program will appear here!\n");

	// Uncomment this block to pass the first stage
	int server_fd, client_addr_len;
	struct sockaddr_in client_addr;

	// Get the server descriptor
	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd == -1) {
		printf("Socket creation failed: %s...\n", strerror(errno));
		return 1;
	}
	
	// Since the tester restarts your program quite often, setting SO_REUSEADDR
	// ensures that we don't run into 'Address already in use' errors
	int reuse = 1;
	if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
		printf("SO_REUSEADDR failed: %s \n", strerror(errno));
		return 1;
	}
	
	struct sockaddr_in serv_addr = { .sin_family = AF_INET ,
									 .sin_port = htons(6379),
									 .sin_addr = { .s_addr = htonl(INADDR_ANY) },
									};
	
	if (bind(server_fd, (struct sockaddr *) &serv_addr, sizeof(serv_addr)) != 0) {
		printf("Bind failed: %s \n", strerror(errno));
		return 1;
	}
	
	int connection_backlog = 5;
	if (listen(server_fd, connection_backlog) != 0) {
		printf("Listen failed: %s \n", strerror(errno));
		return 1;
	}
	
	printf("Waiting for a client to connect...\n");
	client_addr_len = sizeof(client_addr);

	// Setting up the poller
	struct pollfd fds[MAX_FDS] = {0};
	fds[0].fd = server_fd;
	fds[0].events = POLLIN;
	int nfds = 1;
	
	while (1) {
	    poll(fds, nfds, -1);

		// Loop through the descriptors with updates
		for(int i = 0; i < nfds; i++){

		    // Particular socket has an event
		    if (!(fds[i].revents & POLLIN)) continue;

			// The server fd woke up (creates a client)
			if(fds[i].fd == server_fd){
			
                // Accept the client
                int client_fd = accept(server_fd, (struct sockaddr *) &client_addr, (socklen_t *) &client_addr_len);

                if (client_fd >= 0 && nfds < MAX_FDS){
                    fds[nfds].fd = client_fd;
                    fds[nfds].events = POLLIN;
                    nfds++;
                    printf("Client connected successfully\n");
                }

                else if (client_fd < 0) { 
                    printf("Failed to accept client\n"); 
                }

                else {
                    printf("Max connections reached, can't connect to new clients.");
                    close(client_fd);
                }
			}

			else {
                // Read command from the client
    			// sets the value 0 to a buffer of size BUFFER_SIZE
                memset(buffer, 0, BUFFER_SIZE);
                ssize_t nread = read(fds[i].fd, buffer, BUFFER_SIZE);
                if ( nread <= 0) {
                    printf("Client disconnected\n");
                    close(fds[i].fd);

                    // here we replace this position with the last fd, 
                    // update the total 'n' as well as the current pos of the loop
                    fds[i] = fds[--nfds];
                    i--;
                    continue;
                }
                printf("Received command: %s", buffer);

                // Build the proper RESP response for the code
                ssize_t resp_len = handle_command(buffer, (size_t) nread, response, sizeof(response));
                if(resp_len > 0){
                    // Absolutely important to use resp_len instead of strlen(response), 
                    // because the buffer can have old information as well
                    ssize_t bytes_written = write(fds[i].fd, response, resp_len);
                    if (bytes_written < 0) {
                       	printf("Failed to write to client: %s\n", strerror(errno));
                       	close(fds[i].fd);
                        fds[i] = fds [--nfds];
                        i--;
                   	}
                }
			}
		}
	}
	close(server_fd);

	return 0;
}
