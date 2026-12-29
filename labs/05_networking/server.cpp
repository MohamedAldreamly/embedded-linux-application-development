/*
 * Project     : Embedded Linux Application Development
 * Lab         : 05 - TCP and UDP Networking
 * File        : server.cpp
 * Author      : Mohamed Aldreamly
 * Target      : Debian / NXP i.MX8MP EVK (QEMU)
 * Description : TCP and UDP server; one request/response per run.
 * Usage       : ./server tcp|udp [bind_ip]
 */

#include <iostream>
#include <string>
#include <string_view>
#include <cstdio>
#include <cstdint>
#include <cerrno>
#include <cstdlib>

#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

namespace {

constexpr const char* SERVER_IP = "10.0.2.15";
constexpr std::uint16_t SERVER_PORT = 5000;
constexpr int BACKLOG = 5;
constexpr std::string_view REQUEST = "Hello Server";
constexpr std::string_view RESPONSE = "Hello Client";

bool make_address(sockaddr_in& address, const char* ip)
{
    address.sin_family = AF_INET;
    address.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, ip, &address.sin_addr) != 1) {
        std::cerr << "Invalid IPv4 address: " << ip << '\n';
        return false;
    }
    return true;
}

void print_peer(const sockaddr_in& peer)
{
    char ip[INET_ADDRSTRLEN]{};
    if (inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof(ip)) != nullptr) {
        std::cout << "Client: " << ip << ':' << ntohs(peer.sin_port) << '\n';
    }
}

bool set_receive_timeout(int fd)
{
    const timeval timeout{5, 0};

    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO,
                   &timeout, sizeof(timeout)) < 0) {
        std::perror("SO_RCVTIMEO failed");
        return false;
    }
    return true;
}

int open_bound_socket(int type, const char* ip)
{
    const int fd = socket(AF_INET, type, 0);

    if (fd < 0) {
        std::perror("Socket failed");
        return -1;
    }

    // Allow quick restarts of the TCP lab server.
    if (type == SOCK_STREAM) {
        const int enabled = 1;
        if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR,
                       &enabled, sizeof(enabled)) < 0) {
            std::perror("SO_REUSEADDR failed");
            close(fd);
            return -1;
        }
    }

    sockaddr_in address{};
    if (!make_address(address, ip)) {
        close(fd);
        return -1;
    }

    if (bind(fd, reinterpret_cast<const sockaddr*>(&address),
             sizeof(address)) < 0) {
        std::perror("Bind failed");
        close(fd);
        return -1;
    }

    return fd;
}

// TCP is a byte stream, so a short send must not lose data.
bool send_all(int fd, std::string_view message)
{
    std::size_t total = 0;
    while (total < message.size()) {
        const ssize_t count = send(fd, message.data() + total,
                                   message.size() - total, MSG_NOSIGNAL);
        if (count < 0) {
            if (errno == EINTR) continue;
            std::perror("TCP send failed");
            return false;
        }
        if (count == 0) {
            std::cerr << "TCP send made no progress\n";
            return false;
        }
        total += static_cast<std::size_t>(count);
    }
    return true;
}

// For this lab, the expected message length is known.
bool recv_exact(int fd, std::string& message, std::size_t length)
{
    message.resize(length);
    std::size_t total = 0;

    while (total < length) {
        const ssize_t count = recv(fd, message.data() + total,
                                   length - total, MSG_WAITALL);
        if (count < 0) {
            if (errno == EINTR) continue;
            std::perror("TCP recv failed");
            return false;
        }
        if (count == 0) {
            std::cerr << "Connection closed before complete message\n";
            return false;
        }
        total += static_cast<std::size_t>(count);
    }
    return true;
}

int run_tcp_server(const char* ip)
{
    const int serverFd = open_bound_socket(SOCK_STREAM, ip);
    if (serverFd < 0) return EXIT_FAILURE;

    if (listen(serverFd, BACKLOG) < 0) {
        std::perror("Listen failed");
        close(serverFd);
        return EXIT_FAILURE;
    }

    std::cout << "TCP Server listening on " << ip << ':' << SERVER_PORT
              << std::endl;

    sockaddr_in peerAddress{};
    socklen_t peerLength = sizeof(peerAddress);
    const int connectionFd = accept(
        serverFd, reinterpret_cast<sockaddr*>(&peerAddress), &peerLength);

    if (connectionFd < 0) {
        std::perror("Accept failed");
        close(serverFd);
        return EXIT_FAILURE;
    }

    std::cout << "Client connected\n";
    print_peer(peerAddress);

    std::string message;
    bool passed = set_receive_timeout(connectionFd)
                  && recv_exact(connectionFd, message, REQUEST.size());

    if (passed) {
        std::cout << "RX: " << message << '\n';
        passed = (std::string_view(message) == REQUEST);
        if (!passed) std::cerr << "Unexpected TCP request\n";
    }

    if (passed) {
        passed = send_all(connectionFd, RESPONSE);
        if (passed) std::cout << "TX: " << RESPONSE << '\n';
    }

    close(connectionFd);
    close(serverFd);

    std::cout << "TCP test: " << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}

int run_udp_server(const char* ip)
{
    const int serverFd = open_bound_socket(SOCK_DGRAM, ip);
    if (serverFd < 0) return EXIT_FAILURE;

    // UDP does not need listen() or accept().
    std::cout << "UDP Server listening on " << ip << ':' << SERVER_PORT
              << std::endl;

    char buffer[256]{};
    sockaddr_in peerAddress{};
    socklen_t peerLength = sizeof(peerAddress);

    const ssize_t received = recvfrom(
        serverFd, buffer, sizeof(buffer), 0,
        reinterpret_cast<sockaddr*>(&peerAddress), &peerLength);

    if (received < 0) {
        std::perror("UDP recvfrom failed");
        close(serverFd);
        return EXIT_FAILURE;
    }

    print_peer(peerAddress);
    const std::string_view message(buffer, static_cast<std::size_t>(received));
    std::cout << "RX: " << message << '\n';

    bool passed = (message == REQUEST);
    if (!passed) {
        std::cerr << "Unexpected UDP request\n";
    } else {
        const ssize_t sent = sendto(
            serverFd, RESPONSE.data(), RESPONSE.size(), 0,
            reinterpret_cast<const sockaddr*>(&peerAddress), peerLength);

        passed = (sent == static_cast<ssize_t>(RESPONSE.size()));
        if (sent < 0) std::perror("UDP sendto failed");
        else if (!passed) std::cerr << "Incomplete UDP send\n";
        if (passed) std::cout << "TX: " << RESPONSE << '\n';
    }

    close(serverFd);

    std::cout << "UDP test: " << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: server tcp|udp [bind_ip]\n";
        return EXIT_FAILURE;
    }

    const std::string protocol = argv[1];
    const char* ip = (argc == 3) ? argv[2] : SERVER_IP;

    if (protocol == "tcp") return run_tcp_server(ip);
    if (protocol == "udp") return run_udp_server(ip);

    std::cerr << "Invalid protocol: " << protocol << '\n';
    return EXIT_FAILURE;
}
