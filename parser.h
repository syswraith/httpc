#pragma once
#include <stddef.h>
#include <stdlib.h>

typedef enum {
    GET,
    POST,
    PUT,
    DELETE,
    HEAD,
    PATCH,
    OPTIONS,
    TRACE
} Methods;

/*
POST /api/users HTTP/1.1\r\n
Host: example.com\r\n
Content-Type: application/json\r\n
Content-Length: 18\r\n
\r\n
{"name": "Alex"}
*/

typedef struct {
    char *key;
    char *value;
} Header;

typedef struct {
    char *content;
    size_t content_length;
    size_t cursor;
    size_t line;
    size_t beginning_of_line;
} Lexer;


typedef struct HTTP_Request {
    Methods Method;
    /*
     * URI is a heap copy of the path exactly as the client sent it.
     * The router decides what a path maps to, so the parser never
     * rewrites it. It is NULL when the request line could not be parsed.
     */
    char *URI;
    double HTTP_version;
    /*
     * Headers is an array of Header pointers owned by this request.
     * Header_count says how many entries were actually filled in, which
     * is what the caller needs in order to free them safely.
     */
    Header **Headers;
    size_t Header_count;
} HTTP_Request;


/*
 * request_constructor parses one raw HTTP request buffer.
 *
 * The returned request owns URI and Headers. Call request_destructor when
 * you are done with it. On a malformed request line the struct is zeroed
 * and URI is NULL.
 */
HTTP_Request request_constructor(char *request_string);

/*
 * request_destructor frees URI and every header owned by request.
 * Passing an already cleaned request, or a pointer to a zeroed one,
 * is safe.
 */
void request_destructor(HTTP_Request *request);

Lexer Headers_Lexer(char *content, size_t content_length);
Header *Headers_Lexer_Next(Lexer *l);
