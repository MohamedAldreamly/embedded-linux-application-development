/*
 * Project     : Embedded Linux Application Development
 * Lab         : 02 - GPIO Interfacing
 * File        : 03_gpio_control.cpp
 * Author      : Mohamed Aldreamly
 * Target      : NXP i.MX8MP EVK (QEMU)
 * Library     : libgpiod v1.6.3
 * Description : Digital input, output and GPIO edge monitoring.
 * Reference   : libgpiod C++ gpioset, gpioget and gpiomon examples.
 */

 
#include <gpiod.hpp>
#include <cstdlib>
#include <iostream>
#include <chrono>
#include <stdexcept>

namespace {
    void print_event(const ::gpiod::line_event& event)
    {
        if (event.event_type == ::gpiod::line_event::RISING_EDGE)
            ::std::cout << " RISING EDGE";
        else if (event.event_type == ::gpiod::line_event::FALLING_EDGE)
            ::std::cout << "FALLING EDGE";
        else
            throw ::std::logic_error("invalid event type");

        std::cout << '\n';    
    }
}

int main()
{

    gpiod::chip chip("gpiochip0");
    auto lines = chip.get_lines({5, 6, 7});

    //auto line5 = chip.get_line(5);
    gpiod::line_request output_config = {
        "gpio-output-lab",
        gpiod::line_request::DIRECTION_OUTPUT,
        0
    };
    lines[0].request(output_config,0);

    //auto line6 = chip.get_line(6);
    gpiod::line_request input_config = {
        "gpio-input-lab",
        gpiod::line_request::DIRECTION_INPUT,
        0
    };
    lines[1].request(input_config);

    gpiod::line_request event_config = {
        "gpio-event-lab",
        gpiod::line_request::EVENT_BOTH_EDGES,
        0
    };
    lines[2].request(event_config);


    lines[0].set_value(1);
    std::cout << "GPIO is ON\n";
    std::cout << "GPIO Value Line5: " << lines[0].get_value() << '\n';
    std::cout << "GPIO Value Line6: " << lines[1].get_value() << '\n';
   
    std::cin.get();
    lines[0].set_value(0);

    std::cout << "GPIO is OFF\n";
    std::cout << "GPIO Value Line5: " << lines[0].get_value() << '\n';
    std::cout << "GPIO Value Line6: " << lines[1].get_value() << '\n';

    for (int i = 0; i < 10; i++) {
        if (lines[2].event_wait(std::chrono::seconds(1))) {
            print_event(lines[2].event_read());
        } else {
            std::cout << "Waiting for event...\n";
        }
    }

    lines[0].release();
    lines[1].release();
    lines[2].release();

    return EXIT_SUCCESS;

}
