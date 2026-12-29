/*
 * Project     : Embedded Linux Application Development
 * Lab         : 03 - I2C Communication
 * File        : main.cpp
 * Author      : Mohamed Aldreamly
 * Target      : NXP i.MX8MP EVK (QEMU)
 * Description : Discover adapter capabilities and test EEPROM transactions.
 *
 * Assumption  : EEPROM at 0x50 uses an 8-bit memory address.
 * Warning     : The test changes the byte at address 0x10 and leaves it
 *               changed for manual verification from the Debian shell.
 */

#include <iostream>
#include <iomanip>
#include <cstdio>
#include <cstdlib>
#include <cstdint>

#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>

namespace {

constexpr const char* DEVICE = "/dev/i2c-0";
constexpr int SLAVE_ADDRESS = 0x50;
constexpr std::uint8_t MEMORY_ADDRESS = 0x10;
constexpr std::uint8_t TEST_VALUE = 0xCD;

struct I2CFeature {
    const char* name;
    unsigned long mask;
};

constexpr I2CFeature features[] = {
    {"I2C",                      I2C_FUNC_I2C},
    {"SMBus Quick Command",      I2C_FUNC_SMBUS_QUICK},
    {"SMBus Send Byte",          I2C_FUNC_SMBUS_WRITE_BYTE},
    {"SMBus Receive Byte",       I2C_FUNC_SMBUS_READ_BYTE},
    {"SMBus Write Byte",         I2C_FUNC_SMBUS_WRITE_BYTE_DATA},
    {"SMBus Read Byte",          I2C_FUNC_SMBUS_READ_BYTE_DATA},
    {"SMBus Write Word",         I2C_FUNC_SMBUS_WRITE_WORD_DATA},
    {"SMBus Read Word",          I2C_FUNC_SMBUS_READ_WORD_DATA},
    {"SMBus Process Call",       I2C_FUNC_SMBUS_PROC_CALL},
    {"SMBus Block Write",        I2C_FUNC_SMBUS_WRITE_BLOCK_DATA},
    {"SMBus Block Read",         I2C_FUNC_SMBUS_READ_BLOCK_DATA},
    {"SMBus Block Process Call", I2C_FUNC_SMBUS_BLOCK_PROC_CALL},
    {"SMBus PEC",                I2C_FUNC_SMBUS_PEC},
    {"I2C Block Write",          I2C_FUNC_SMBUS_WRITE_I2C_BLOCK},
    {"I2C Block Read",           I2C_FUNC_SMBUS_READ_I2C_BLOCK}
};

bool check_count(ssize_t result, ssize_t expected, const char* operation)
{
    if (result < 0) {
        std::perror(operation);
        return false;
    }

    if (result != expected) {
        std::cerr << operation << ": expected " << expected
                  << ", got " << result << '\n';
        return false;
    }

    return true;
}

void print_value(const char* label, std::uint8_t value)
{
    std::cout << label << "0x"
              << std::hex << std::uppercase
              << static_cast<unsigned int>(value)
              << std::dec << std::nouppercase << '\n';
}

bool discover_adapter(int fd)
{
    unsigned long funcs = 0;

    if (ioctl(fd, I2C_FUNCS, &funcs) < 0) {
        std::perror("Failed to get I2C functionality");
        return false;
    }

    std::cout << "\n[Adapter capabilities]\n";
    for (const auto& feature : features) {
        const bool supported = (funcs & feature.mask) == feature.mask;
        std::cout << std::left << std::setw(30) << feature.name
                  << (supported ? "Yes" : "No") << '\n';
    }

    std::cout << "Functionality mask: 0x"
              << std::hex << funcs << std::dec << '\n';

    if ((funcs & I2C_FUNC_I2C) == 0) {
        std::cerr << "Adapter does not support raw I2C transactions.\n";
        return false;
    }

    return true;
}

bool select_slave(int fd)
{
    if (ioctl(fd, I2C_SLAVE, SLAVE_ADDRESS) < 0) {
        std::perror("Failed to select EEPROM");
        return false;
    }

    return true;
}

// One write transaction: memory address + data byte.
bool write_eeprom(int fd, std::uint8_t address, std::uint8_t value)
{
    const std::uint8_t buffer[] = {address, value};

    if (!check_count(write(fd, buffer, sizeof(buffer)),
                     sizeof(buffer), "EEPROM write")) {
        return false;
    }

    // Allow an EEPROM write cycle to complete before reading.
    usleep(10000);
    return true;
}

// Two separate transactions, with a STOP between them.
bool read_eeprom_basic(int fd, std::uint8_t address, std::uint8_t& value)
{
    if (!check_count(write(fd, &address, 1), 1, "Set EEPROM address")) {
        return false;
    }

    return check_count(read(fd, &value, 1), 1, "EEPROM read");
}

// One combined transaction, using a Repeated Start.
bool read_eeprom_combined(int fd, std::uint8_t address, std::uint8_t& value)
{
    struct i2c_msg messages[2] = {};

    messages[0].addr  = SLAVE_ADDRESS;
    messages[0].flags = 0;
    messages[0].len   = 1;
    messages[0].buf   = &address;

    messages[1].addr  = SLAVE_ADDRESS;
    messages[1].flags = I2C_M_RD;
    messages[1].len   = 1;
    messages[1].buf   = &value;

    struct i2c_rdwr_ioctl_data transfer = {};
    transfer.msgs  = messages;
    transfer.nmsgs = 2;

    return check_count(ioctl(fd, I2C_RDWR, &transfer),
                       2, "Combined EEPROM read");
}

bool test_eeprom(int fd)
{
    std::uint8_t before = 0;
    std::uint8_t basic_value = 0;
    std::uint8_t combined_value = 0;

    std::cout << "\n[EEPROM test]\n";
    print_value("Slave address:  ", SLAVE_ADDRESS);
    print_value("Memory address: ", MEMORY_ADDRESS);

    if (!read_eeprom_combined(fd, MEMORY_ADDRESS, before)) {
        return false;
    }

    print_value("Before write:   ", before);

    // Ensure the test actually changes the stored byte.
    const std::uint8_t expected =
        (before == TEST_VALUE) ? 0xAB : TEST_VALUE;

    print_value("Writing:        ", expected);
    if (!write_eeprom(fd, MEMORY_ADDRESS, expected)) {
        return false;
    }

    const bool basic_ok = read_eeprom_basic(fd, MEMORY_ADDRESS, basic_value);
    if (basic_ok) {
        print_value("Basic read:     ", basic_value);
    }

    const bool combined_ok =
        read_eeprom_combined(fd, MEMORY_ADDRESS, combined_value);
    if (combined_ok) {
        print_value("Combined read:  ", combined_value);
    }

    const bool basic_pass = basic_ok && basic_value == expected;
    const bool combined_pass = combined_ok && combined_value == expected;

    std::cout << "Basic test:     " << (basic_pass ? "PASS" : "FAIL") << '\n'
              << "Combined test:  " << (combined_pass ? "PASS" : "FAIL") << '\n';

    print_value("Expected for manual verification: ", expected);
    return basic_pass && combined_pass;
}

} // namespace

int main()
{
    const int fd = open(DEVICE, O_RDWR);

    if (fd < 0) {
        std::perror("Failed to open I2C");
        return EXIT_FAILURE;
    }

    std::cout << "I2C Controller: " << DEVICE << '\n'
              << "File descriptor: " << fd << '\n';

    const bool passed =
        discover_adapter(fd) && select_slave(fd) && test_eeprom(fd);

    close(fd);

    std::cout << "\nResult: " << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
