#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

#include "HTTPRequest.hpp"

using namespace std;

bool parseRequest(const string& raw, HTTPRequest& request) {
    size_t line_end = raw.find("\r\n");
    if (line_end == string::npos) return false;

    string first_line = raw.substr(0, line_end);

    size_t first_space = first_line.find(' ');
    size_t second_space = first_line.find(' ', first_space + 1);

    if (first_space == string::npos ||
        second_space == string::npos ||
        second_space == first_space + 1 ||
        second_space == first_line.length() - 1)
        return false;

    request.method = first_line.substr(0, first_space);
    request.path = first_line.substr(
        first_space + 1,
        second_space - first_space - 1
    );
    request.version = first_line.substr(second_space + 1);

    size_t pos = line_end + 2;

    while (true) {
        size_t header_end = raw.find("\r\n", pos);

        if (header_end == string::npos) return false;

        if (header_end == pos) {
            pos += 2;
            break;
        }

        string header = raw.substr(pos, header_end - pos);
        size_t colon = header.find(':');

        if (colon == string::npos || colon == 0) return false;

        string name = header.substr(0, colon);
        string value = header.substr(colon + 1);

        size_t start = value.find_first_not_of(" \t");
        value = (start == string::npos) ? "" : value.substr(start);

        transform(name.begin(), name.end(), name.begin(),
                  [](unsigned char c) {
                      return tolower(c);
                  });

        request.headers[name].push_back(value);

        pos = header_end + 2;
    }

    request.body = raw.substr(pos);

    return true;
}

int main() {
    int fd_ = socket(AF_INET, SOCK_STREAM, 0);

    if (fd_ == -1) {
        perror("socket");
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(fd_, (sockaddr*)&addr, sizeof(addr)) == -1) {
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

        ssize_t bytes_read = read(
            client_fd,
            buffer,
            sizeof(buffer) - 1
        );

        if (bytes_read <= 0) {
            close(client_fd);
            continue;
        }

        string raw_request(buffer, bytes_read);
        HTTPRequest request;

        if (!parseRequest(raw_request, request)) {
            string response =
                "HTTP/1.1 400 Bad Request\r\n"
                "Content-Length: 0\r\n"
                "Connection: close\r\n"
                "\r\n";

            write(client_fd, response.c_str(), response.length());
            close(client_fd);
            continue;
        }

        cout << "\nReceived Request:\n" << raw_request << "\n";

        cout << "Method: " << request.method << "\n";
        cout << "Path: " << request.path << "\n";
        cout << "Version: " << request.version << "\n";
        cout << "Body: " << request.body << "\n";

        string response_body;
        string status_line;
        string content_type = "text/plain";

        if (request.method == "GET") {

            if (request.path == "/") {
                request.path = "/index.html";
            }

            string filepath = "../public" + request.path;
            ifstream file(filepath);

            if (file.is_open()) {
                stringstream buffer_stream;
                buffer_stream << file.rdbuf();

                response_body = buffer_stream.str();
                status_line = "HTTP/1.1 200 OK\r\n";
                content_type = "text/html";
            } else {
                response_body = "<h1>404 Not Found</h1>";
                status_line = "HTTP/1.1 404 Not Found\r\n";
                content_type = "text/html";
            }

        } else if (request.method == "POST") {

            cout << "Processing POST request...\n";
            cout << "Received POST body: " << request.body << "\n";

            response_body = "POST request received successfully.\n";
            response_body += "Submitted data:\n";
            response_body += request.body;

            status_line = "HTTP/1.1 200 OK\r\n";

        } else {

            response_body = "<h1>405 Method Not Allowed</h1>";
            status_line = "HTTP/1.1 405 Method Not Allowed\r\n";
            content_type = "text/html";

        }

        string response = status_line;
        response += "Content-Type: " + content_type + "\r\n";
        response += "Content-Length: " +
                    to_string(response_body.length()) + "\r\n";
        response += "Connection: close\r\n";
        response += "\r\n";
        response += response_body;

        ssize_t n = write(
            client_fd,
            response.c_str(),
            response.length()
        );

        if (n < 0) {
            perror("write");
        }

        close(client_fd);
    }

    close(fd_);
    return 0;
}

