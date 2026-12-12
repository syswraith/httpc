enum Methods {
    GET,
    POST,
    PUT,
    DELETE,
    HEAD,
    PATCH,
    OPTIONS,
    TRACE
};

struct Header {
    int key;
    int value;
};

typedef struct Header Header;

struct HTTP_Request {
    enum Methods Method;
    char *URI;
    double HTTP_version;
    Header User_agent;
    Header Accept_encoding;
    Header Content_length;
    Header Connection;
};

typedef struct HTTP_Request HTTP_Request;

HTTP_Request *request_constructor(char *request_string);
