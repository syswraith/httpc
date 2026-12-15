#include <ctype.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "./parser.h"

HTTP_Request request_constructor(char *request_string)
{
    HTTP_Request request = {0};
    if (request_string == NULL) {
        return request;
    }

    size_t req_len = strlen(request_string);

    // Parse request line without mutating the rest of the buffer unexpectedly
    char *line_end = strstr(request_string, "\r\n");
    if (line_end == NULL) {
        return request;
    }

    size_t req_line_len = (size_t)(line_end - request_string);
    char *req_line = malloc(req_line_len + 1);
    if (req_line == NULL) {
        return request;
    }
    memcpy(req_line, request_string, req_line_len);
    req_line[req_line_len] = '\0';

    char *Method = strtok(req_line, " ");
    char *URI = strtok(NULL, " ");
    char *ver_str = strtok(NULL, " ");

    double Version = 0.0;
    if (ver_str != NULL) {
        char *slash = strchr(ver_str, '/');
        char *endptr = NULL;
        Version = strtod(slash ? slash + 1 : ver_str, &endptr);
    }

    // Headers start right after the first "\r\n"
    size_t starting_cursor = (size_t)(line_end - request_string) + 2;

    // Find the blank line "\r\n\r\n" marking end of headers
    size_t header_end = starting_cursor;
    int found_end = 0;
    while (header_end + 3 < req_len) {
        if (request_string[header_end] == '\r' &&
            request_string[header_end + 1] == '\n' &&
            request_string[header_end + 2] == '\r' &&
            request_string[header_end + 3] == '\n') {
            found_end = 1;
            break;
        }
        header_end++;
    }

    size_t headers_len = found_end ? (header_end - starting_cursor) : (req_len - starting_cursor);

    // Count header lines inside [starting_cursor, starting_cursor + headers_len)
    int lines = 0;
    for (size_t i = starting_cursor; i + 1 < starting_cursor + headers_len; i++) {
        if (request_string[i] == '\r' && request_string[i + 1] == '\n') {
            lines++;
            i++; // skip '\n'
        }
    }

    Header **headers = NULL;
    if (lines > 0) {
        headers = calloc((size_t)lines + 1, sizeof(Header *));
        if (headers != NULL) {
            Lexer lexer = Headers_Lexer(request_string + starting_cursor, headers_len);
            for (int i = 0; i < lines; i++) {
                Header *h = Headers_Lexer_Next(&lexer);
                if (h == NULL) {
                    break;
                }
                headers[i] = h;
                printf("%s: %s\n", h->key, h->value);
            }
        }
    }

    if (Method != NULL && URI != NULL) {
        Methods request_method;
        if (strcmp(Method, "GET") == 0) {
            request_method = GET;
        } else if (strcmp(Method, "POST") == 0) {
            request_method = POST;
        } else if (strcmp(Method, "PUT") == 0) {
            request_method = PUT;
        } else {
            request_method = HEAD;
        }

        char *uri_copy = NULL;
        if (strcmp(URI, "/") == 0) {
            uri_copy = strdup("/index.html");
        } else {
            uri_copy = strdup(URI);
        }

        request.Method = request_method;
        request.URI = uri_copy;
        request.HTTP_version = Version;
        request.Headers = headers;
    }

    free(req_line);
    return request;
}

Lexer Headers_Lexer(char *content, size_t content_length)
{
    Lexer lexer;
    lexer.content = content;
    lexer.content_length = content_length;
    lexer.cursor = 0;
    return lexer;
}

Header *Headers_Lexer_Next(Lexer *l)
{
    if (l == NULL || l->content == NULL || l->cursor >= l->content_length) {
        return NULL;
    }

    size_t start_name = l->cursor;
    while (l->cursor < l->content_length && l->content[l->cursor] != ':') {
        l->cursor++;
    }
    if (l->cursor >= l->content_length) {
        return NULL;
    }
    size_t name_len = l->cursor - start_name;

    // Skip ':' and optional whitespace before value
    l->cursor++;
    while (l->cursor < l->content_length &&
           (l->content[l->cursor] == ' ' || l->content[l->cursor] == '\t')) {
        l->cursor++;
    }

    size_t start_val = l->cursor;
    while (l->cursor < l->content_length && l->content[l->cursor] != '\r') {
        l->cursor++;
    }
    size_t val_len = l->cursor - start_val;

    // Advance past "\r\n" if present
    if (l->cursor + 1 < l->content_length &&
        l->content[l->cursor] == '\r' &&
        l->content[l->cursor + 1] == '\n') {
        l->cursor += 2;
    } else if (l->cursor < l->content_length && l->content[l->cursor] == '\r') {
        l->cursor += 1;
    }

    char *key = malloc(name_len + 1);
    char *value = malloc(val_len + 1);
    Header *header = malloc(sizeof(Header));

    if (key == NULL || value == NULL || header == NULL) {
        free(key);
        free(value);
        free(header);
        return NULL;
    }

    memcpy(key, l->content + start_name, name_len);
    key[name_len] = '\0';

    memcpy(value, l->content + start_val, val_len);
    value[val_len] = '\0';

    header->key = key;
    header->value = value;
    return header;
}
