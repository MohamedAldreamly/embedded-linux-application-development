/*
 * Project     : Embedded Linux Application Development
 * Lab         : 02 - GPIO Interfacing
 * File        : 02_line_discovery.cpp
 * Author      : Mohamed Aldreamly
 * Target      : NXP i.MX8MP EVK (QEMU)
 * Library     : libgpiod v1.6.3
 * Description : GPIO line inspection and configuration discovery.
 * Reference   : libgpiod C++ gpioinfo example.
 */

#include <gpiod.hpp>
#include <cstdlib>
#include <iostream>
int main(int argc, char **argv)
{
	if (argc != 1) {
		::std::cerr << "usage: " << argv[0] << ::std::endl;
		return EXIT_FAILURE;
	}

    gpiod::chip chip("gpiochip0");
    for (auto& lit: ::gpiod::line_iter(chip)) {
        ::std::cout << "\tline ";
        ::std::cout.width(3);
        ::std::cout << lit.offset() << ": ";
        ::std::cout.width(12);
        ::std::cout << (lit.name().empty() ? "unnamed" : lit.name());
        ::std::cout << " ";
        ::std::cout.width(12);
        ::std::cout << (lit.is_used() ? lit.consumer() : "unused");
        ::std::cout << " ";
        ::std::cout.width(8);
        ::std::cout << (lit.direction() == ::gpiod::line::DIRECTION_INPUT ? "input" : "output");
        ::std::cout << " ";
        ::std::cout.width(10);
        ::std::cout << (lit.active_state() == ::gpiod::line::ACTIVE_LOW
                            ? "active-low" : "active-high");
        ::std::cout << ::std::endl;
    }
    return EXIT_SUCCESS;

}
