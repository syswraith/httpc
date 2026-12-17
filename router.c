#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "./router.h"

/*
 * create_router allocates the Router struct and the Handler array behind it.
 *
 * Both allocations are checked. If either one fails we free whatever was
 * already allocated and return NULL, so the caller gets one clear failure
 * value instead of a half-built router.
 */
Router *create_router(size_t capacity)
{
    Router *router = malloc(sizeof(Router));
    if (router == NULL) {
        return NULL;
    }

    router->capacity = capacity;
    router->count = 0;
    router->handlers = malloc(sizeof(Handler) * capacity);
    if (router->handlers == NULL) {
        free(router);
        return NULL;
    }

    return router;
}

/*
 * free_router walks every registered handler and frees the two path strings
 * that route() duplicated, then frees the array and the router itself.
 *
 * Only entries up to count are touched, because entries past count were
 * never initialized.
 */
void free_router(Router *router)
{
    if (router == NULL) {
        return;
    }

    for (size_t i = 0; i < router->count; i++) {
        free(router->handlers[i].urlpath);
        free(router->handlers[i].filepath);
    }

    free(router->handlers);
    free(router);
}

/*
 * route adds one urlpath -> directory mapping to the table.
 *
 * We copy both strings so the table owns its own memory. That means the
 * caller can pass a temporary buffer and still have a valid route later.
 *
 * We also reject duplicate url paths. With first-match lookup a duplicate
 * would make the later entry unreachable, so failing loudly here is better
 * than silently storing an ambiguous table.
 */
int route(const char *urlpath, const char *filepath, Router *router)
{
    if (router == NULL || urlpath == NULL || filepath == NULL) {
        return -1;
    }

    if (router->count >= router->capacity) {
        fprintf(stderr, "route: routing table is full, cannot add \"%s\"\n", urlpath);
        return -1;
    }

    for (size_t i = 0; i < router->count; i++) {
        if (strcmp(router->handlers[i].urlpath, urlpath) == 0) {
            fprintf(stderr, "route: duplicate url path \"%s\"\n", urlpath);
            return -1;
        }
    }

    char *url_copy = strdup(urlpath);
    char *file_copy = strdup(filepath);
    if (url_copy == NULL || file_copy == NULL) {
        free(url_copy);
        free(file_copy);
        return -1;
    }

    router->handlers[router->count].urlpath = url_copy;
    router->handlers[router->count].filepath = file_copy;
    router->count++;

    return 0;
}

/*
 * match_prefix finds the handler whose urlpath is the longest prefix of
 * urlpath.
 *
 * A prefix only counts when it lands on a path boundary: the mount must be
 * the whole path or be followed by '/'. That way a mount of "/projects"
 * matches "/projects/x" but not "/projectsx". The root mount "/" is the one
 * exception, since its remainder starts right after the slash with no
 * second slash to find.
 *
 * prefix_len is set to the matched mount's length so the caller knows where
 * the remainder of the request path begins.
 */
static Handler *match_prefix(Router *router, const char *urlpath, size_t *prefix_len)
{
    Handler *best = NULL;
    size_t best_len = 0;

    for (size_t i = 0; i < router->count; i++) {
        const char *mount = router->handlers[i].urlpath;
        size_t mount_len = strlen(mount);

        if (strncmp(mount, urlpath, mount_len) != 0) {
            continue;
        }

        int is_root = (mount_len == 1 && mount[0] == '/');
        int on_boundary = (urlpath[mount_len] == '\0' || urlpath[mount_len] == '/');
        if (!is_root && !on_boundary) {
            continue;
        }

        if (best == NULL || mount_len > best_len) {
            best = &router->handlers[i];
            best_len = mount_len;
        }
    }

    if (best != NULL && prefix_len != NULL) {
        *prefix_len = best_len;
    }

    return best;
}

/*
 * router_resolve maps a request path to a file inside a mounted directory.
 *
 * The steps are:
 *   1. Find the longest matching mount.
 *   2. Walk the remainder segment by segment, rejecting ".." and skipping
 *      empty and "." segments.
 *   3. Append each safe segment to the mount's directory.
 *   4. If the result is a directory, append index.html.
 *   5. Confirm the final path is a regular file.
 *
 * Rejecting ".." rather than normalizing it is deliberate: a normalized
 * path is harder to reason about, and refusing the request outright keeps
 * every resolved path inside its mount.
 */
int router_resolve(Router *router, const char *urlpath, char *out_path,
        size_t out_size)
{
    if (router == NULL || urlpath == NULL || out_path == NULL || out_size == 0) {
        return -1;
    }

    size_t prefix_len = 0;
    Handler *handler = match_prefix(router, urlpath, &prefix_len);
    if (handler == NULL) {
        return 0;
    }

    /*
     * Start with the mount's directory. Everything after this is appended
     * one validated segment at a time.
     */
    int written = snprintf(out_path, out_size, "%s", handler->filepath);
    if (written < 0 || (size_t)written >= out_size) {
        return -1;
    }

    const char *cursor = urlpath + prefix_len;
    while (*cursor != '\0') {
        /* Collapse repeated slashes, for example "//projects". */
        while (*cursor == '/') {
            cursor++;
        }
        if (*cursor == '\0') {
            break;
        }

        const char *segment = cursor;
        while (*cursor != '\0' && *cursor != '/') {
            cursor++;
        }
        size_t segment_len = (size_t)(cursor - segment);

        /* "." means the current directory, so it adds nothing. */
        if (segment_len == 1 && segment[0] == '.') {
            continue;
        }

        /* ".." would climb out of the mount, so refuse the request. */
        if (segment_len == 2 && segment[0] == '.' && segment[1] == '.') {
            return -1;
        }

        int n = snprintf(out_path + written, out_size - (size_t)written,
                "/%.*s", (int)segment_len, segment);
        if (n < 0 || (size_t)n >= out_size - (size_t)written) {
            return -1;
        }
        written += n;
    }

    /*
     * If the path names a directory, serve the index page inside it. This is
     * what makes both "/projects" and "/projects/" return the projects page.
     */
    struct stat info;
    if (stat(out_path, &info) != 0) {
        return 0;
    }

    if (S_ISDIR(info.st_mode)) {
        int n = snprintf(out_path + written, out_size - (size_t)written, "/index.html");
        if (n < 0 || (size_t)n >= out_size - (size_t)written) {
            return -1;
        }
        if (stat(out_path, &info) != 0) {
            return 0;
        }
    }

    /* Sockets, devices, and other non-regular files are not served. */
    if (!S_ISREG(info.st_mode)) {
        return 0;
    }

    return 1;
}
