#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <stdbool.h>
#include <netinet/in.h>
#include <pthread.h>

#include "./client.h"

const unsigned int PORT = 8080;
const unsigned int connections = 100;

// generic error and die function to avoid verbose error handling
void error_and_die(char *error) {
        perror(error);
        exit(EXIT_FAILURE);
}


int main() {
    // create a socket, in which case it returns a file descriptor
    // actually i want to see what this looks like
    // INADDR_ANY basically is the wildcard ipv4 address
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd == -1)
        error_and_die("Socket creation failed");

    // create a struct and fill out its contents
    // identical to the server_fd
    // htons converts host bits to network bits
    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
        .sin_addr.s_addr = INADDR_ANY
    };

    // int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
    // memory layout
    // sockaddr is 2b of family + 14b data (more generic interface)
    // sockaddr_in is 2b of family + 2b port + 4b address + 8b pad
    int bind_status = bind(server_fd,
            (struct sockaddr *) &server_addr,  // cast to generic interface
            sizeof(server_addr));

    if (bind_status == -1)
        error_and_die("Socket binding failed");

    int status = listen(server_fd, connections);

    if (status == -1)
        error_and_die("Listening failed");

    printf("Listening on port %u...\n", PORT);

    while (true) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);

        int *client_fd = malloc(sizeof(int));

        if (client_fd == NULL)
            error_and_die("Malloc failed");

        *client_fd = accept(server_fd,
                (struct sockaddr *) &client_addr,
                &addr_len);

        if (*client_fd == -1) {
            free(client_fd);
            error_and_die("Accepting connection failed");
        }

        pthread_t client_thread;
        int thread_status = pthread_create(&client_thread,
                NULL,
                handle_connections,
                (void *) client_fd);

        if (thread_status != 0) {
            free(client_fd);
            close(server_fd);
            error_and_die("Thread creation failed");
        }

        int detach_status = pthread_detach(client_thread);
        if (detach_status != 0) {
            pthread_join(client_thread, NULL);
            fprintf(stderr, "Thread detaching failed: %s\n",
                    strerror(detach_status));
        }
    }

    close(server_fd);

    return EXIT_SUCCESS;
}

