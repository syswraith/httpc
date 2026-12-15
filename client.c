#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <stdbool.h>
#include <netinet/in.h>
#include <pthread.h>

#include "./client.h"
#include "./parser.h"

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

    HTTP_Request request = request_constructor(buffer);

    if (request.Method == GET
            && !strcmp("/index.html", request.URI)
            && request.HTTP_version >= 1.1 && request.HTTP_version < 1.2
       ) {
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
                body);

        ssize_t bytes_sent = send(client_fd, response, strlen(response), 0);

        if (bytes_sent == -1) {
            perror("Sending data failed");
            close(client_fd);
            return NULL;
        }
    }

    close(client_fd);
    return NULL;
}

