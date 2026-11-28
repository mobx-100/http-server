# HTTP Server from Scratch (C++)

A minimal HTTP/1.1 server built from scratch in C++ using POSIX sockets. No external libraries — just the OS.

## Features (current)
- TCP server listening on port 8080
- Parses incoming HTTP request (logs to stdout)
- Returns valid HTTP/1.1 response with status line, headers, and body

## Build & Run
\`\`\`bash
make
./server
\`\`\`

Then open http://localhost:8080 in a browser, or:
\`\`\`bash
curl -v http://localhost:8080
\`\`\`

## Roadmap
- [ ] Serve files from disk (`index.html`, etc.)
- [ ] Parse request path and method
- [ ] Return proper 404 / 400 errors
- [ ] Multi-client support (threads or epoll)

## Tech
C++17, POSIX sockets, Make
