#pragma once
#include <stddef.h>

/*
 * One Handler is a single entry in the routing table.
 *
 * It maps a URL prefix, for example "/projects", to a directory on disk,
 * for example "content/projects". Any request path under that prefix is
 * resolved inside the directory, so "/projects/index.html" and
 * "/projects/anything.html" both land in content/projects.
 *
 * Both strings are owned by the Router that holds this Handler. They are
 * duplicated when the route is registered and freed when the router is
 * destroyed, so a caller may pass literals, stack buffers, or heap strings
 * without worrying about how long they live.
 */
typedef struct {
    char *urlpath;
    char *filepath;
} Handler;

/*
 * Router is a fixed-capacity table of Handlers.
 *
 * count is how many entries are currently registered.
 * capacity is how many entries the table can hold before it is full.
 * handlers points to an array of exactly capacity Handlers.
 */
typedef struct {
    size_t count;
    size_t capacity;
    Handler *handlers;
} Router;

/*
 * create_router allocates an empty table that can hold up to capacity
 * routes. Returns NULL when memory runs out.
 */
Router *create_router(size_t capacity);

/*
 * free_router releases the table, every stored path string, and the
 * router itself. Passing NULL is allowed and does nothing.
 */
void free_router(Router *router);

/*
 * route registers one mount from a URL prefix to a directory.
 *
 * The strings are copied, so the caller keeps ownership of whatever it
 * passed in. Returns 0 on success. Returns -1 when the table is full,
 * when the same urlpath is already registered, or when memory runs out.
 */
int route(const char *urlpath, const char *filepath, Router *router);

/*
 * router_resolve turns a request path into a file path on disk.
 *
 * It picks the longest registered prefix that matches urlpath, appends the
 * rest of the request path to that mount's directory, and writes the result
 * into out_path. If the result is a directory, "/index.html" is appended.
 *
 * Returns 1 when out_path names a regular file, 0 when nothing matches or
 * the file does not exist, and -1 when the path is unsafe (it contains
 * "..") or out_path is too small to hold the result.
 */
int router_resolve(Router *router, const char *urlpath, char *out_path,
        size_t out_size);
