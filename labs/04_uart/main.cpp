/*
 * Project     : Embedded Linux Application Development
 * Lab         : 04 - UART Communication
 * File        : main.cpp
 * Author      : Mohamed Aldreamly
 * Target      : Debian / NXP i.MX8MP EVK (QEMU)
 * Description : Bidirectional serial communication test using termios.
 *
 * The two virtual serial ports are connected by socat.
 * PTYs test the Linux user-space interface, not electrical UART timing.
 */

#include <iostream>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cerrno>

#include <fcntl.h>
#include <unistd.h>
#include <termios.h>

namespace {

constexpr const char* UART0 = "/tmp/uart0";
constexpr const char* UART1 = "/tmp/uart1";

bool configure_uart(int fd)
{
    struct termios tty{};

    // Read the existing settings.
    if (tcgetattr(fd, &tty) < 0) {
        std::perror("Failed to read UART settings");
        return false;
    }

    // Disable terminal processing and echo.
    cfmakeraw(&tty);

    // 9600 baud, 8 data bits, no parity, 1 stop bit.
    if (cfsetispeed(&tty, B9600) < 0 ||
        cfsetospeed(&tty, B9600) < 0) {
        std::perror("Failed to set baud rate");
        return false;
    }

    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;
    tty.c_cflag &= ~PARENB;
    tty.c_cflag &= ~CSTOPB;
    tty.c_cflag |= CREAD | CLOCAL;

    // Disable hardware and software flow control.
    tty.c_cflag &= ~CRTSCTS;
    tty.c_iflag &= ~(IXON | IXOFF | IXANY);

    // Return immediately when data arrives, or after 1 second.
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 10;

    // Apply the configuration.
    if (tcsetattr(fd, TCSANOW, &tty) < 0) {
        std::perror("Failed to configure UART");
        return false;
    }

    return true;
}

int open_uart(const char* device)
{
    const int fd = open(device, O_RDWR | O_NOCTTY);

    if (fd < 0) {
        std::perror(device);
        return -1;
    }

    if (!configure_uart(fd)) {
        close(fd);
        return -1;
    }

    std::cout << device << " opened (requested 9600 8N1)\n";
    return fd;
}

bool write_all(int fd, const std::string& message)
{
    std::size_t sent = 0;

    while (sent < message.size()) {
        const ssize_t count =
            write(fd, message.data() + sent, message.size() - sent);

        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::perror("UART write");
            return false;
        }

        if (count == 0) {
            std::cerr << "UART write made no progress\n";
            return false;
        }

        sent += static_cast<std::size_t>(count);
    }

    return true;
}

bool read_exact(int fd, std::string& received, std::size_t length)
{
    received.resize(length);
    std::size_t total = 0;

    // UART is a byte stream: one read may return only part of a message.
    while (total < length) {
        const ssize_t count =
            read(fd, received.data() + total, length - total);

        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::perror("UART read");
            received.resize(total);
            return false;
        }

        if (count == 0) {
            std::cerr << "UART read timeout or end of stream\n";
            received.resize(total);
            return false;
        }

        total += static_cast<std::size_t>(count);
    }

    return true;
}

bool test_direction(int tx_fd, int rx_fd,
                    const char* direction, const std::string& message)
{
    std::cout << "\n[" << direction << "]\n";
    std::cout << "TX: " << message << '\n';

    if (!write_all(tx_fd, message)) {
        std::cout << "Test: FAIL\n";
        return false;
    }

    std::string received;
    const bool read_ok = read_exact(rx_fd, received, message.size());

    std::cout << "RX: " << received << '\n';

    const bool passed = read_ok && (received == message);
    std::cout << "Test: " << (passed ? "PASS" : "FAIL") << '\n';

    return passed;
}

} // namespace

int main()
{
    const int fd0 = open_uart(UART0);
    if (fd0 < 0) {
        return EXIT_FAILURE;
    }

    const int fd1 = open_uart(UART1);
    if (fd1 < 0) {
        close(fd0);
        return EXIT_FAILURE;
    }

    // Clear previous test data on both virtual ports before starting.
    if (tcflush(fd0, TCIOFLUSH) < 0 ||
        tcflush(fd1, TCIOFLUSH) < 0) {
        std::perror("Failed to clear UART buffers");
        close(fd0);
        close(fd1);
        return EXIT_FAILURE;
    }

    const bool forward =
        test_direction(fd0, fd1, "UART0 -> UART1", "Hello from UART0");

    const bool backward =
        test_direction(fd1, fd0, "UART1 -> UART0", "Hello from UART1");

    close(fd0);
    close(fd1);

    const bool passed = forward && backward;
    std::cout << "\nResult: " << (passed ? "PASS" : "FAIL") << '\n';

    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
