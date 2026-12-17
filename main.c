#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "./client.h"
#include "./router.h"

const unsigned int PORT = 8080;
const unsigned int connections = 100;

/*
 * error_and_die prints the system error for the last failed call and exits.
 *
 * It is used for failures the server cannot recover from, such as being
 * unable to create the listening socket.
 */
void error_and_die(const char *error)
{
    perror(error);
    exit(EXIT_FAILURE);
}

/*
 * stop_requested is set by the signal handler and read by the accept loop.
 *
 * sig_atomic_t is the one type the C standard guarantees can be read and
 * written safely from a signal handler. volatile stops the compiler from
 * caching the value in a register across the loop.
 */
static volatile sig_atomic_t stop_requested = 0;

/*
 * handle_signal only records that a shutdown was asked for.
 *
 * A signal handler may only call async-signal-safe functions, so it does no
 * printing, no allocation, and no cleanup. The main loop notices the flag
 * and does the real work in normal context.
 */
static void handle_signal(int signum)
{
    (void)signum;
    stop_requested = 1;
}

int main(void)
{
    /*
     * The routing table maps URL paths to files on disk. Capacity is just
     * an upper bound on how many routes can be registered before route()
     * starts returning -1.
     */
    Router *router = create_router(100);
    if (router == NULL) {
        error_and_die("Router creation failed");
    }

    /*
     * Every URL path is resolved inside content/. The root mount handles
     * everything: "/" finds content/index.html, "/projects" finds the
     * directory content/projects and its index.html, and any other path is
     * looked up as a real file under content/.
     */
    if (route("/", "content", router) != 0) {
        error_and_die("Route registration failed");
    }

    /*
     * Create the listening socket. AF_INET means IPv4, SOCK_STREAM means
     * TCP, and 0 lets the kernel pick the protocol that fits.
     */
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        error_and_die("Socket creation failed");
    }

    /*
     * Allow the port to be reused while old connections are still in the
     * kernel's TIME_WAIT state. Without this, restarting right after the
     * server closes a connection fails with EADDRINUSE for up to a minute,
     * even though the old process is long gone. The option must be set
     * before bind().
     */
    int reuse = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
        error_and_die("Setting SO_REUSEADDR failed");
    }

    /*
     * Fill in the address to listen on. INADDR_ANY is the wildcard address,
     * so the server accepts connections on every local interface. htons
     * converts the port from host byte order to network byte order.
     */
    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(PORT),
        .sin_addr.s_addr = INADDR_ANY
    };

    /*
     * bind attaches the socket to that address. The sockaddr_in is cast to
     * the generic sockaddr because bind only knows the generic interface:
     * family plus a fixed block of address bytes.
     */
    int bind_status = bind(server_fd, (struct sockaddr *)&server_addr,
            sizeof(server_addr));
    if (bind_status == -1) {
        error_and_die("Socket binding failed");
    }

    /*
     * listen marks the socket as passive and sets the backlog, which is how
     * many connections may wait to be accepted before the kernel refuses.
     */
    int status = listen(server_fd, connections);
    if (status == -1) {
        error_and_die("Listening failed");
    }

    printf("Listening on port %u...\n", PORT);

    /*
     * Catch Ctrl+C and a plain kill so the loop can stop and the listening
     * socket can be closed on purpose. sa_flags stays 0, so a blocked call
     * is interrupted instead of being restarted automatically.
     */
    struct sigaction action = {0};
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;

    if (sigaction(SIGINT, &action, NULL) == -1 ||
            sigaction(SIGTERM, &action, NULL) == -1) {
        error_and_die("Signal handler setup failed");
    }

    /*
     * Accept connections until a signal asks us to stop. Each connection
     * gets its own detached thread so one slow client cannot block the
     * others.
     */
    while (!stop_requested) {
        /*
         * Wait for a connection with a timeout instead of blocking forever
         * in accept(). poll() returns early on a signal, and the timeout
         * guarantees the stop flag is re-checked at least twice a second.
         */
        struct pollfd listener = {.fd = server_fd, .events = POLLIN};
        int ready = poll(&listener, 1, 500);

        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            error_and_die("Polling failed");
        }
        if (ready == 0 || !(listener.revents & POLLIN)) {
            continue;
        }
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);

        /*
         * Allocate both pieces of per-connection state on the heap. A stack
         * local would be reused by the next loop iteration while the thread
         * is still running, which is a race and a use-after-return.
         */
        int *client_fd = malloc(sizeof(int));
        thread_struct *args = malloc(sizeof(thread_struct));
        if (client_fd == NULL || args == NULL) {
            free(client_fd);
            free(args);
            error_and_die("Malloc failed");
        }

        *client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &addr_len);
        if (*client_fd == -1) {
            free(client_fd);
            free(args);

            /*
             * A signal can land between poll() and accept(), in which case
             * accept() fails with EINTR. That is a normal shutdown, not an
             * error, so go back and let the loop condition stop us.
             */
            if (errno == EINTR) {
                continue;
            }
            error_and_die("Accepting connection failed");
        }

        /*
         * The thread takes ownership of both allocations and frees them in
         * handle_connections. main must not touch them after this point.
         */
        args->client_fd = client_fd;
        args->router = router;

        pthread_t client_thread;
        int thread_status = pthread_create(&client_thread, NULL,
                handle_connections, (void *)args);
        if (thread_status != 0) {
            free(client_fd);
            free(args);
            close(server_fd);
            error_and_die("Thread creation failed");
        }

        /*
         * Detach so the thread reclaims its own resources when it exits and
         * main never has to join it.
         */
        int detach_status = pthread_detach(client_thread);
        if (detach_status != 0) {
            pthread_join(client_thread, NULL);
            fprintf(stderr, "Thread detaching failed: %s\n", strerror(detach_status));
        }
    }

    /*
     * Close the listening socket so the port is released right away.
     *
     * The router is deliberately not freed here. Client threads are
     * detached and may still be reading it, and returning from main ends
     * the process, which reclaims all of that memory at once. Freeing it
     * first would only create a use-after-free race for no gain.
     */
    close(server_fd);

    return EXIT_SUCCESS;
}
