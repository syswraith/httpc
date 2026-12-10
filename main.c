#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <stdbool.h>
#include <netinet/in.h>
#include <pthread.h>

const unsigned int PORT = 8080;
const unsigned int connections = 100;

// generic error and die function to avoid verbose error handling
void error_and_die(char *error) {
        perror(error);
        exit(EXIT_FAILURE);
}

void *handle_connections(void *args) 
{
    int *client_fd_ptr = (int *) args;
    int client_fd = *client_fd_ptr;
    free(client_fd_ptr);

    char buffer[4096];

    ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer) - 1, 0);

    if (bytes_received == -1 || bytes_received == 0) {
        perror("Data receiving failed");
        close(client_fd);
        return NULL;
    }
        

    buffer[bytes_received] = '\0';

    printf("Received request:\n%s\n", buffer);

    char body[256];
    const char *message = "womp womp nigga";
    snprintf(body, sizeof(body), "<h1>%s</h1>", message);

    char response[512];
    snprintf(response, sizeof(response),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html\r\n"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n"
            "\r\n"
            "%s",
            strlen(body),
            body

            );

    ssize_t bytes_sent = send(client_fd, response, strlen(response), 0);

    if (bytes_sent == -1) {
        perror("Sending data failed");
        close(client_fd);
        return NULL;
    }

    close(client_fd);
    return NULL;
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
        int thread_status = pthread_create(&client_thread, NULL, handle_connections, (void *) client_fd);

        if (thread_status != 0) {
            free(client_fd);
            close(server_fd);
            error_and_die("Thread creation failed");
        }

        int detach_status = pthread_detach(client_thread);
        if (detach_status != 0) {
            pthread_join(client_thread, NULL);
            fprintf(stderr, "Thread detaching failed: %s\n", strerror(detach_status));
        }
    }

    close(server_fd);

    return EXIT_SUCCESS;
}

