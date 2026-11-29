#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string>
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

    std::cout << "Listening...\n";
    int client_fd = accept(fd_, nullptr, nullptr);

    if (client_fd == -1) {
        perror("accept");
        close(client_fd);
        return 1;
    }

    std::string response = "HTTP/1.1 200 OK\r\n"
                           "Client-Type: yui\r\n"
                           "Content-Length: 22\r\n"
                           "\r\n"
                           "Welcome to the server\n";
                           
    ssize_t n = write(client_fd, response.c_str(), response.length());
  
    if (n < 0) {
        perror("write");
        return 1;
    }
    close(client_fd);
    close(fd_);

    return 0;
}
