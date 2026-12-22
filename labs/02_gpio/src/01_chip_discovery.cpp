
#include <gpiod.hpp>
#include <iostream>

#include <cstdlib>


int main(int argc, char **argv)
{
        
    if (argc != 1) {
        ::std::cerr << "usage: " << argv[0] << ::std::endl;
        return EXIT_FAILURE;
    }

    unsigned int total_lines = 0;   

    for (auto& it : gpiod::make_chip_iter()){
        total_lines += it.num_lines();
        ::std::cout << "Chip name: " << it.name() << "["
                    << it.label() << "] ("
                    << it.num_lines() << "Lines)" << ::std::endl;         
    }
    std::cout << "Total GPIO Lines: " << total_lines << std::endl;        
    return EXIT_SUCCESS;
}