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
#include "./router.h"

/*
 * send_all writes exactly len bytes to fd.
 *
 * send() is allowed to write fewer bytes than asked, especially on a socket
 * with a full buffer, so we loop until everything is out. Returns 0 when all
 * bytes were written and -1 on any error or disconnect.
 */
static int send_all(int fd, const char *data, size_t len)
{
    size_t sent = 0;

    while (sent < len) {
        ssize_t written = send(fd, data + sent, len - sent, 0);
        if (written <= 0) {
            return -1;
        }
        sent += (size_t)written;
    }

    return 0;
}

/*
 * content_type_for guesses a Content-Type from the file extension.
 *
 * We only serve files that the routing table points at, so this list only
 * needs to cover the kinds of files this project actually has. Anything
 * unknown falls back to a generic byte stream, which browsers download.
 */
static const char *content_type_for(const char *path)
{
    const char *dot = strrchr(path, '.');

    if (dot == NULL) {
        return "application/octet-stream";
    }
    if (strcmp(dot, ".html") == 0 || strcmp(dot, ".htm") == 0) {
        return "text/html";
    }
    if (strcmp(dot, ".md") == 0 || strcmp(dot, ".txt") == 0) {
        return "text/plain";
    }
    if (strcmp(dot, ".css") == 0) {
        return "text/css";
    }
    if (strcmp(dot, ".js") == 0) {
        return "text/javascript";
    }

    return "application/octet-stream";
}

/*
 * send_response builds one complete HTTP/1.1 response and writes it out.
 *
 * The status line and headers are formatted into a small stack buffer. The
 * body is sent afterwards as raw bytes, because it may contain NUL bytes or
 * anything else that snprintf would mangle. Connection: close tells the
 * client that this socket is done after the response.
 */
static void send_response(int fd, const char *status, const char *content_type,
        const char *body, size_t body_len)
{
    char header[512];
    int header_len = snprintf(header, sizeof(header),
            "HTTP/1.1 %s\r\n"
            "Content-Type: %s\r\n"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n"
            "\r\n",
            status, content_type, body_len);

    if (header_len < 0 || (size_t)header_len >= sizeof(header)) {
        return;
    }

    if (send_all(fd, header, (size_t)header_len) != 0) {
        return;
    }
    if (body != NULL && body_len > 0) {
        send_all(fd, body, body_len);
    }
}

/*
 * send_file reads path into memory and sends it as a 200 response.
 *
 * Opening the whole file at once keeps the code simple and is fine for the
 * small pages this server serves. Returns 0 on success and -1 when the file
 * cannot be opened or read, so the caller can answer with a 500 instead.
 *
 * Note that path comes from the routing table and never from the request
 * URI, so a client cannot use ".." to escape the served files. If that ever
 * changes, the path would have to be normalized and checked first.
 */
static int send_file(int fd, const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return -1;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return -1;
    }

    long size = ftell(file);
    if (size < 0) {
        fclose(file);
        return -1;
    }
    rewind(file);

    char *data = malloc((size_t)size);
    if (data == NULL && size > 0) {
        fclose(file);
        return -1;
    }

    size_t read_count = fread(data, 1, (size_t)size, file);
    fclose(file);

    if (read_count != (size_t)size) {
        free(data);
        return -1;
    }

    send_response(fd, "200 OK", content_type_for(path), data, (size_t)size);
    free(data);

    return 0;
}

/*
 * handle_connections is the body of one client thread.
 *
 * args is a heap allocated thread_struct that this thread owns, so it is
 * freed here once its contents are copied out. The thread then reads one
 * request, routes it, serves the matching file, and closes the socket.
 */
void *handle_connections(void *args)
{
    thread_struct *arguments = (thread_struct *) args;

    int client_fd = *arguments->client_fd;
    Router *router = arguments->router;

    /*
     * The fd and the argument struct were allocated per connection in
     * accept loop. Copy what we need and free both now, so nothing leaks
     * and no other thread can see this connection's arguments.
     */
    free(arguments->client_fd);
    free(arguments);

    /*
     * Read one chunk of the request. HTTP requests here are tiny, so a
     * single 4 KB read is enough. The -1 leaves room for the terminator.
     */
    char buffer[4096];
    ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer) - 1, 0);

    if (bytes_received <= 0) {
        if (bytes_received == -1) {
            perror("Data receiving failed");
        }
        close(client_fd);
        return NULL;
    }

    buffer[bytes_received] = '\0';

    HTTP_Request request = request_constructor(buffer);

    /*
     * A malformed request line leaves URI NULL. Answer 400 instead of
     * dereferencing it later.
     */
    if (request.URI == NULL) {
        const char *body = "bad request\n";
        send_response(client_fd, "400 Bad Request", "text/plain", body, strlen(body));
        request_destructor(&request);
        close(client_fd);
        return NULL;
    }

    /*
     * This server only knows how to serve files, so anything that is not a
     * GET gets a 405 rather than a confusing empty reply.
     */
    if (request.Method != GET) {
        const char *body = "method not allowed\n";
        send_response(client_fd, "405 Method Not Allowed", "text/plain", body, strlen(body));
        request_destructor(&request);
        close(client_fd);
        return NULL;
    }

    /*
     * The router is the only thing that decides which file a URL path maps
     * to. It writes the resolved file path into file_path.
     *
     * A negative result means the path was unsafe, such as one containing
     * "..", so it gets 400. Zero means no file matched, so 404. A positive
     * result names a real file, and a read failure there is a 500.
     */
    char file_path[4096];
    int resolved = router_resolve(router, request.URI, file_path, sizeof(file_path));

    if (resolved < 0) {
        const char *body = "bad request\n";
        send_response(client_fd, "400 Bad Request", "text/plain", body, strlen(body));
    } else if (resolved == 0) {
        const char *body = "not found\n";
        send_response(client_fd, "404 Not Found", "text/plain", body, strlen(body));
    } else if (send_file(client_fd, file_path) != 0) {
        const char *body = "internal server error\n";
        send_response(client_fd, "500 Internal Server Error", "text/plain", body, strlen(body));
    }

    request_destructor(&request);
    close(client_fd);

    return NULL;
}
