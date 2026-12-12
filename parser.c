#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "./parser.h"

HTTP_Request *request_constructor(char *request_string)
{
    HTTP_Request *request = malloc(sizeof(HTTP_Request));
    char *Method = strtok(request_string, " ");
    char *URI = strtok(NULL, " ");
    char *endptr;
    float Version = strtof(strtok(NULL, " ") + 5, &endptr);

    if (Method != NULL && URI != NULL) {
        enum Methods request_method;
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
        request->Method = request_method;
        request->URI = URI;
        request->HTTP_version = Version;
    }

    return request;
}
