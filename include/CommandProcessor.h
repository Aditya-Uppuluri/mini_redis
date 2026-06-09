#pragma once

#include "KeyValueStore.h"

#include <string>
#include <sstream>
#include <vector>
#include <iostream>
#include <algorithm>

/**
 * @brief Interactive REPL that parses text commands and dispatches to KeyValueStore.
 *
 * Supported commands:
 *
 *   SET   <key> <value> [EX <seconds>]
 *   GET   <key>
 *   DEL   <key>
 *   EXISTS <key>
 *   TTL   <key>
 *   SIZE
 *   SAVE  [filepath]
 *   LOAD  [filepath]
 *   HELP
 *   EXIT  (or QUIT)
 */
class CommandProcessor
{
public:
    explicit CommandProcessor(KeyValueStore& store) : store_(store) {}

    /**
     * @brief Run the REPL until the user types EXIT / QUIT or the stream ends.
     */
    void run(std::istream& in  = std::cin,
             std::ostream& out = std::cout);

    /**
     * @brief Execute a single command line and write the response to `out`.
     *
     * @return false if the command is EXIT/QUIT and the loop should terminate.
     */
    bool execute(const std::string& line, std::ostream& out);

private:
    KeyValueStore& store_;

    static std::vector<std::string> tokenize(const std::string& line);
    static std::string              toUpper(std::string s);
    static void                     printHelp(std::ostream& out);
};
