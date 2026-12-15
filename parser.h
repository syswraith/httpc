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
    char *URI;
    double HTTP_version;
    Header **Headers;
} HTTP_Request;


HTTP_Request request_constructor(char *request_string);
Lexer Headers_Lexer(char *content, size_t content_length);
Header *Headers_Lexer_Next(Lexer *l);
