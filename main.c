#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <stdbool.h>
#include <netinet/in.h>

const unsigned int PORT = 8080;
const unsigned int connections = 10;

// generic error and die function to avoid verbose error handling
void error_and_die(char *error, int check) {
    if (check == -1) {
        perror(error);
        exit(EXIT_FAILURE);
    }
}

int main() {
    // create a socket, in which case it returns a file descriptor
    // actually i want to see what this looks like
    // INADDR_ANY basically is the wildcard ipv4 address
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    error_and_die("Socket creation failed", server_fd);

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
    error_and_die("Socket binding failed", bind_status);

    int status = listen(server_fd, connections);
    error_and_die("Listening failed", (status == -1));

    printf("Listening on port %u...\n", PORT);

    while (true) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);

        int client_fd = accept(server_fd,
                (struct sockaddr *) &client_addr,
                &addr_len);

        error_and_die("Accepting connection failed", client_fd);

        char buffer[4096];

        ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        error_and_die("Receiving data failed", bytes_received);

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
        error_and_die("Sending response failed", bytes_sent);

        close(client_fd);
    }

    close(server_fd);

    return EXIT_SUCCESS;
}

