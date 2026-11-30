#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <zlib.h>

#include "HTTPRequest.hpp"

using namespace std;

string toLower(string s) {
    for (int i = 0; i < s.size(); i++) {
        if (s[i] >= 'A' && s[i] <= 'Z') {
            s[i] = s[i] + 32;
        }
    }
    return s;
}

bool parseRequest(const string& raw, HTTPRequest& request) {
    size_t line_end = raw.find("\r\n");
    if (line_end == string::npos) return false;

    string first_line = raw.substr(0, line_end);
    size_t first_space = first_line.find(' ');
    size_t second_space = first_line.find(' ', first_space + 1);

    if (first_space == string::npos || second_space == string::npos ||
        second_space == first_space + 1 || second_space == first_line.size() - 1) {
        return false;
    }

    request.method = first_line.substr(0, first_space);
    request.path = first_line.substr(first_space + 1,
                                     second_space - first_space - 1);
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

        string name = toLower(header.substr(0, colon));
        string value = header.substr(colon + 1);

        size_t start = value.find_first_not_of(" \t");
        if (start == string::npos) value.clear();
        else value = value.substr(start);

        request.headers[name] = value;
        pos = header_end + 2;
    }

    request.body = raw.substr(pos);
    return true;
}

bool readRequest(int client_fd, HTTPRequest& request) {
    string raw_request;
    char buffer[4096];
    size_t header_end = string::npos;

    //receive until the complete header section arrives.
    while (header_end == string::npos) {
        ssize_t n = read(client_fd, buffer, sizeof(buffer));
        if (n <= 0) return false;

        raw_request.append(buffer, n);
        header_end = raw_request.find("\r\n\r\n");
    }

    // Find Content-Length.
    size_t content_length = 0;
    string headers = toLower(raw_request.substr(0, header_end));
    size_t length_pos = headers.find("content-length:");

    if (length_pos != string::npos) {
        length_pos += 15;
        string length_value = headers.substr(length_pos);
        stringstream ss(length_value);
        ss >> content_length;
    }

    // Continue reading until the complete body has arrived.
    size_t expected_size = header_end + 4 + content_length;

    while (raw_request.size() < expected_size) {
        ssize_t n = read(client_fd, buffer, sizeof(buffer));
        if (n <= 0) return false;
        raw_request.append(buffer, n);
    }

    return parseRequest(raw_request, request);
}

bool sendAll(int client_fd, const string& data) {
    size_t sent = 0;

    while (sent < data.size()) {
        ssize_t n = send(client_fd, data.data() + sent,
                         data.size() - sent, MSG_NOSIGNAL);
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }

    return true;
}

string getContentType(const string& path) {
    size_t dot = path.find_last_of('.');
    if (dot == string::npos) return "application/octet-stream";

    string extension = toLower(path.substr(dot));

    if (extension == ".html") return "text/html";
    if (extension == ".css") return "text/css";
    if (extension == ".js") return "application/javascript";
    if (extension == ".txt") return "text/plain";
    if (extension == ".json") return "application/json";
    if (extension == ".png") return "image/png";
    if (extension == ".jpg" || extension == ".jpeg") return "image/jpeg";
    if (extension == ".svg") return "image/svg+xml";

    return "application/octet-stream";
}

bool gzipCompress(const string& input, string& output) {
    z_stream stream{};

    // MAX_WBITS + 16 tells zlib to create a gzip-format stream.
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED,
                     MAX_WBITS + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        return false;
    }

    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
    stream.avail_in = static_cast<uInt>(input.size());

    char buffer[4096];
    int result;

    do {
        stream.next_out = reinterpret_cast<Bytef*>(buffer);
        stream.avail_out = sizeof(buffer);

        result = deflate(&stream, Z_FINISH);
        if (result != Z_OK && result != Z_STREAM_END && result != Z_BUF_ERROR) {
            deflateEnd(&stream);
            return false;
        }

        output.append(buffer, sizeof(buffer) - stream.avail_out);
    } while (result != Z_STREAM_END);

    deflateEnd(&stream);
    return true;
}

string makeResponse(const string& status, const string& content_type,
                    const string& body, bool keep_alive, bool use_gzip) {
    string response_body = body;
    bool compressed = false;

    if (use_gzip && !body.empty()) {
        string compressed_body;
        if (gzipCompress(body, compressed_body)) {
            response_body = compressed_body;
            compressed = true;
        }
    }

    string response = "HTTP/1.1 " + status + "\r\n";
    response += "Content-Type: " + content_type + "\r\n";
    response += "Content-Length: " + to_string(response_body.size()) + "\r\n";
    response += keep_alive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";

    if (compressed) response += "Content-Encoding: gzip\r\n";
    response += "Vary: Accept-Encoding\r\n";
    response += "\r\n";
    response += response_body;

    return response;
}

void handleRequest(int client_fd, const HTTPRequest& request, bool keep_alive) {
    string response_body;
    string status = "200 OK";
    string content_type = "text/plain";

    if (request.method == "GET") {
        string path = request.path;

        if (path == "/") path = "/index.html";

        //requests cannot use ../ to leave public/.
        if (path.find("..") != string::npos) {
            status = "404 Not Found";
            response_body = "<h1>404 Not Found</h1>";
            content_type = "text/html";
        } else {
            string filepath = "public" + path;
            ifstream file(filepath, ios::binary);

            if (file.is_open()) {
                stringstream file_buffer;
                file_buffer << file.rdbuf();
                response_body = file_buffer.str();
                content_type = getContentType(path);
            } else {
                status = "404 Not Found";
                response_body = "<h1>404 Not Found</h1>";
                content_type = "text/html";
            }
        }
    } else if (request.method == "POST") {
        if (request.path == "/echo") {
            response_body = request.body;
        } else if (request.path == "/submit") {
            response_body = "POST request received.\nSubmitted data:\n" + request.body;
        } else {
            status = "404 Not Found";
            response_body = "<h1>404 Not Found</h1>";
            content_type = "text/html";
        }
    } else {
        status = "405 Method Not Allowed";
        response_body = "<h1>405 Method Not Allowed</h1>";
        content_type = "text/html";
    }

    bool accepts_gzip = false;
    auto encoding = request.headers.find("accept-encoding");
    if (encoding != request.headers.end() &&
        toLower(encoding->second).find("gzip") != string::npos) {
        accepts_gzip = true;
    }

    string response = makeResponse(status, content_type, response_body,
                                   keep_alive, accepts_gzip);
    sendAll(client_fd, response);
}

void handleClient(int client_fd) {
    while (true) {
        HTTPRequest request;

        if (!readRequest(client_fd, request)) break;

        cout << "\n" << request.method << " " << request.path << "\n";
        cout << "HTTP version: " << request.version << "\n";

        // HTTP/1.1 uses persistent connections by default.
        bool keep_alive = (request.version == "HTTP/1.1");
        auto connection = request.headers.find("connection");
        if (connection != request.headers.end() &&
            toLower(connection->second) == "close") {
            keep_alive = false;
        }

        handleRequest(client_fd, request, keep_alive);

        if (!keep_alive) break;
    }

    close(client_fd);
}

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    int reuse = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(8080);
    address.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_fd, (sockaddr*)&address, sizeof(address)) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 10) == -1) {
        perror("listen");
        close(server_fd);
        return 1;
    }

    cout << "HTTP server listening on port 8080...\n";

    while (true) {
        int client_fd = accept(server_fd, nullptr, nullptr);

        if (client_fd == -1) {
            perror("accept");
            continue;
        }

        // Each client gets its own thread.
        thread client_thread(handleClient, client_fd);
        client_thread.detach();
    }

    close(server_fd);
    return 0;
}
