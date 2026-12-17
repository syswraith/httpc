#pragma once

#include "./router.h"

typedef struct {
    int *client_fd;
    Router *router;
} thread_struct;


void *handle_connections(void *args);
