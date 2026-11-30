# Simple HTTP Server in C++

A simple HTTP server built using C++ and Linux POSIX sockets.

I built this project to understand how an HTTP server works behind the scenes instead of relying on frameworks or libraries that handle everything for me.

### What it can do

- Handle GET and POST requests
- Parse basic HTTP requests and headers
- Serve static HTML, CSS and JavaScript files
- Handle multiple client connections using threads
- Support HTTP Keep-Alive connections
- Compress responses using Gzip
- Handle basic errors like 404 and 405

### Built With

- C++17
- Linux POSIX Sockets
- CMake
- Pthreads
- zlib

### How to Run

Install the dependencies (Fedora):

```bash
sudo dnf install gcc-c++ cmake make zlib-devel
```

Build the project:

```bash
cmake ..
cmake --build .
```

Start the server:

```bash
./build/httpserver
```

The server runs at [http://localhost:8080](http://localhost:8080).


