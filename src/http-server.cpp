#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string>
#include <fstream>
#include <sstream>

using namespace std;

int main() {
    int fd_ = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(fd_, (sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(fd_);
        return 1;
    }

    if (listen(fd_, 5) < 0) {
        perror("listen");
        close(fd_);
        return 1;
    }

    cout << "Listening on port 8080...\n";

    while (true) {
        int client_fd = accept(fd_, nullptr, nullptr);

        if (client_fd == -1) {
            perror("accept");
            continue;
        }

        char buffer[4096] = {0};
        ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);

        if (bytes_read <= 0) {
            close(client_fd);
            continue;
        }

        string request(buffer);
        cout << "\nReceived Request:\n" << request << "\n";
        
        //parsing path and method
        size_t first_line_end = request.find("\r\n");
        string first_line = request.substr(0, first_line_end);
        size_t first_space = first_line.find(' ');
        size_t second_space = first_line.find(' ', first_space + 1);
        string method = first_line.substr(0, first_space);
        string path = first_line.substr(first_space + 1, second_space - first_space - 1);

        cout << "Method: " << method << " | Path: " << path << "\n";

        if (path == "/"){
            path = "/index.html";
        }

        string filepath = "../public" + path;
        ifstream file(filepath);

        string response_body;
        string status_line;

        if (file.is_open()) {
            stringstream buffer_stream;
            buffer_stream << file.rdbuf();
            response_body = buffer_stream.str();
            status_line = "HTTP/1.1 200 OK\r\n";
        } else {
            response_body = "<h1>404 Not Found</h1>";
            status_line = "HTTP/1.1 404 Not Found\r\n";
        }

        string response = status_line;
        response += "Content-Type: text/html\r\n";
        response += "Content-Length: " + to_string(response_body.length()) + "\r\n";
        response += "\r\n";
        response += response_body;

        ssize_t n = write(client_fd, response.c_str(), response.length());

        if (n < 0) {
            perror("write");
        }

        close(client_fd);
    }

    close(fd_);
    return 0;
}

