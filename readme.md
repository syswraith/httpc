# httpc

A tiny multithreaded HTTP server in C.

## Done

- TCP server on port 8080, one detached thread per connection
- HTTP request line and header parsing
- Prefix routing table that resolves URL paths to files under content/
- Directory requests fall back to index.html, so /projects and
  /projects/index.html both work
- Static file serving with a content type picked from the extension
- 400, 404, 405, and 500 responses
- SO_REUSEADDR for fast restarts and graceful shutdown on SIGINT/SIGTERM
