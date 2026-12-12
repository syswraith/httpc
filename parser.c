#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "./parser.h"

// borrowing from tsoding's stream: https://youtu.be/AqyZztKlSGQ?t=1361 
Lexer Headers_Lexer(char *content, size_t content_length) 
{
    Lexer lexer;

    lexer.content = content;
    lexer.content_length = content_length;
    lexer.cursor = 0;

    return lexer;
}

// Header *Headers_Lexer_Next(Lexer *l)
void Headers_Lexer_Next(Lexer *l)
{
    char header_name[50];
    char header_value[100];

    size_t start_header_name = l->cursor;
    size_t end_header_name = 0;
    while (l->content[(l->cursor)] != ':' && l->cursor < l->content_length) {
        l->cursor++;
        end_header_name++;
    }
    strncpy(header_name, l->content + start_header_name, end_header_name);
    header_name[end_header_name] = '\0';

    // to move it to the first character of value
    l->cursor += 2;

    size_t start_value = l->cursor;
    size_t end_value = 0;
    while (l->content[(l->cursor)] != '\r' && l->cursor < l->content_length) {
        l->cursor++;
        end_value += 1;
    }

    strncpy(header_value , l->content + start_value, end_value);
    header_value[end_value] = '\0';

    printf("%s|%s\n", header_name, header_value);
    
    // atp the header is at \r
    // increment it by 2 chars to put it on the new line
    l->cursor += 2;
}


HTTP_Request request_constructor(char *request_string)
{
    HTTP_Request request;

    char *Method = strtok(request_string, " ");
    char *URI = strtok(NULL, " ");
    char *endptr;
    float Version = strtof(strtok(NULL, " ") + 5, &endptr);

    if (Method != NULL && URI != NULL) {
        Methods request_method;
        if (!strcmp(Method, "GET")) {
            request_method = GET;
        } else if (!strcmp(Method, "POST")) {
            request_method = POST;
        } else if (!strcmp(Method, "PUT")) {
            request_method = PUT;
        } else {
            request_method = HEAD;
        }

        if (!strcmp(URI, "/")) {
            URI = "/index.html";
        }

        // manual overrides
        request.Method = request_method;
        request.URI = URI;
        request.HTTP_version = Version;
    }

    return request;
}

int main() {

    char *content = "Host: example.com\r\n"
                    "Content-Type: application/json\r\n"
                    "Content-Length: 18\r\n";

    Lexer l = Headers_Lexer(content, strlen(content));
    Headers_Lexer_Next(&l);
    Headers_Lexer_Next(&l);

}
