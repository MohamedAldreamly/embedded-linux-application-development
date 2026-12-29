/*
 * Project     : Embedded Linux Application Development
 * Lab         : 05 - TCP and UDP Networking
 * File        : client.cpp
 * Author      : Mohamed Aldreamly
 * Target      : Debian / NXP i.MX8MP EVK (QEMU)
 * Description : TCP and UDP client; one request/response per run.
 * Usage       : ./client tcp|udp [server_ip]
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
constexpr std::string_view REQUEST = "Hello Server";
constexpr std::string_view RESPONSE = "Hello Client";

bool make_destination(sockaddr_in& destination, const char* ip)
{
    destination.sin_family = AF_INET;
    destination.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, ip, &destination.sin_addr) != 1) {
        std::cerr << "Invalid server IPv4 address: " << ip << '\n';
        return false;
    }
    return true;
}

bool set_receive_timeout(int fd)
{
    // Prevent the client from waiting forever for a missing response.
    const timeval timeout{5, 0};

    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO,
                   &timeout, sizeof(timeout)) < 0) {
        std::perror("SO_RCVTIMEO failed");
        return false;
    }
    return true;
}

void print_local_endpoint(int fd)
{
    sockaddr_in localAddress{};
    socklen_t length = sizeof(localAddress);

    if (getsockname(fd, reinterpret_cast<sockaddr*>(&localAddress),
                    &length) == 0) {
        char ip[INET_ADDRSTRLEN]{};
        if (inet_ntop(AF_INET, &localAddress.sin_addr, ip, sizeof(ip))) {
            std::cout << "Local endpoint: " << ip << ':'
                      << ntohs(localAddress.sin_port) << '\n';
        }
    }
}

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

int run_tcp_client(const char* ip)
{
    const int clientFd = socket(AF_INET, SOCK_STREAM, 0);
    if (clientFd < 0) {
        std::perror("Socket failed");
        return EXIT_FAILURE;
    }

    sockaddr_in destination{};
    if (!make_destination(destination, ip)) {
        close(clientFd);
        return EXIT_FAILURE;
    }

    if (connect(clientFd, reinterpret_cast<const sockaddr*>(&destination),
                sizeof(destination)) < 0) {
        std::perror("Connect failed");
        close(clientFd);
        return EXIT_FAILURE;
    }

    std::cout << "TCP connected to " << ip << ':' << SERVER_PORT << '\n';
    print_local_endpoint(clientFd);

    bool passed = set_receive_timeout(clientFd)
                  && send_all(clientFd, REQUEST);
    if (passed) std::cout << "TX: " << REQUEST << '\n';

    std::string message;
    if (passed) {
        passed = recv_exact(clientFd, message, RESPONSE.size());
        if (passed) {
            std::cout << "RX: " << message << '\n';
            passed = (std::string_view(message) == RESPONSE);
            if (!passed) std::cerr << "Unexpected TCP response\n";
        }
    }

    close(clientFd);

    std::cout << "TCP test: " << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}

int run_udp_client(const char* ip)
{
    const int clientFd = socket(AF_INET, SOCK_DGRAM, 0);
    if (clientFd < 0) {
        std::perror("Socket failed");
        return EXIT_FAILURE;
    }

    sockaddr_in destination{};
    if (!make_destination(destination, ip) ||
        !set_receive_timeout(clientFd)) {
        close(clientFd);
        return EXIT_FAILURE;
    }

    // UDP does not need connect() for sendto()/recvfrom().
    std::cout << "UDP destination: " << ip << ':' << SERVER_PORT << '\n';

    const ssize_t sent = sendto(
        clientFd, REQUEST.data(), REQUEST.size(), 0,
        reinterpret_cast<const sockaddr*>(&destination),
        sizeof(destination));

    if (sent < 0 || sent != static_cast<ssize_t>(REQUEST.size())) {
        if (sent < 0) std::perror("UDP sendto failed");
        else std::cerr << "Incomplete UDP send\n";
        close(clientFd);
        return EXIT_FAILURE;
    }

    std::cout << "TX: " << REQUEST << '\n';

    char buffer[256]{};
    sockaddr_in peerAddress{};
    socklen_t peerLength = sizeof(peerAddress);

    const ssize_t received = recvfrom(
        clientFd, buffer, sizeof(buffer), 0,
        reinterpret_cast<sockaddr*>(&peerAddress), &peerLength);

    if (received < 0) {
        std::perror("UDP recvfrom failed");
        close(clientFd);
        return EXIT_FAILURE;
    }

    const std::string_view message(buffer, static_cast<std::size_t>(received));
    std::cout << "RX: " << message << '\n';

    // Verify both the response and its sender.
    const bool passed = (message == RESPONSE)
        && (peerAddress.sin_addr.s_addr == destination.sin_addr.s_addr)
        && (peerAddress.sin_port == destination.sin_port);

    if (!passed) std::cerr << "Unexpected UDP response or sender\n";

    close(clientFd);

    std::cout << "UDP test: " << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: client tcp|udp [server_ip]\n";
        return EXIT_FAILURE;
    }

    const std::string protocol = argv[1];
    const char* ip = (argc == 3) ? argv[2] : SERVER_IP;

    if (protocol == "tcp") return run_tcp_client(ip);
    if (protocol == "udp") return run_udp_client(ip);

    std::cerr << "Invalid protocol: " << protocol << '\n';
    return EXIT_FAILURE;
}
