#include "CommandProcessor.h"
#include "KeyValueStore.h"

#include <iostream>
#include <string>
#include <cstdlib>

int main(int argc, char* argv[])
{
    // Parse optional --capacity flag, e.g.:  ./mini_redis --capacity 100
    std::size_t capacity = 0; // 0 = unlimited

    for (int i = 1; i < argc - 1; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--capacity" || arg == "-c")
        {
            try
            {
                int cap = std::stoi(argv[i + 1]);
                if (cap > 0)
                    capacity = static_cast<std::size_t>(cap);
            }
            catch (...) { /* ignore bad value */ }
        }
    }

    KeyValueStore   store(capacity);
    CommandProcessor repl(store);

    repl.run(std::cin, std::cout);

    return EXIT_SUCCESS;
}
