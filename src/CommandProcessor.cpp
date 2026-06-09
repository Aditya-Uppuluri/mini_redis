#include "CommandProcessor.h"

#include <sstream>
#include <algorithm>
#include <stdexcept>

// ─── Helpers ──────────────────────────────────────────────────────────────────

std::vector<std::string> CommandProcessor::tokenize(const std::string& line)
{
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string tok;
    while (iss >> tok)
        tokens.push_back(tok);
    return tokens;
}

std::string CommandProcessor::toUpper(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), ::toupper);
    return s;
}

void CommandProcessor::printHelp(std::ostream& out)
{
    out <<
R"(
┌─────────────────────────────────────────────────────┐
│                   mini-redis  help                  │
├──────────────────────────┬──────────────────────────┤
│  SET  <key> <val> [EX N] │  Store value (TTL opt.)  │
│  GET  <key>              │  Retrieve value           │
│  DEL  <key>              │  Delete key               │
│  EXISTS <key>            │  1 if present, 0 if not   │
│  TTL  <key>              │  Seconds remaining        │
│  SIZE                    │  Number of live keys      │
│  SAVE [path]             │  Snapshot to JSON         │
│  LOAD [path]             │  Restore from JSON        │
│  HELP                    │  Show this message        │
│  EXIT | QUIT             │  Quit the REPL            │
└──────────────────────────┴──────────────────────────┘
)";
}

// ─── run ──────────────────────────────────────────────────────────────────────

void CommandProcessor::run(std::istream& in, std::ostream& out)
{
    out << "\033[1;32m"
        << "  __  __ _       _   _____          _ _     \n"
        << " |  \\/  (_)_ __ (_) |  __ \\  ___  __| (_)___\n"
        << " | |\\/| | | '_ \\| | | |__) |/ _ \\/ _` | / __|\n"
        << " | |  | | | | | | | |  _  /|  __/ (_| | \\__ \\\n"
        << " |_|  |_|_|_| |_|_| |_| \\_\\ \\___|\\__,_|_|___/\n"
        << "\033[0m"
        << "\033[90m  In-memory key-value store  |  type HELP\033[0m\n\n";

    std::string line;
    while (true)
    {
        out << "\033[1;36mmini-redis>\033[0m ";
        out.flush();

        if (!std::getline(in, line))
            break;

        if (line.empty())
            continue;

        bool cont = execute(line, out);
        if (!cont)
            break;
    }
}

// ─── execute ──────────────────────────────────────────────────────────────────

bool CommandProcessor::execute(const std::string& line, std::ostream& out)
{
    auto tokens = tokenize(line);
    if (tokens.empty())
        return true;

    const std::string cmd = toUpper(tokens[0]);

    try
    {
        // ── EXIT / QUIT ──────────────────────────────────────────────────────
        if (cmd == "EXIT" || cmd == "QUIT")
        {
            out << "Bye!\n";
            return false;
        }

        // ── HELP ─────────────────────────────────────────────────────────────
        if (cmd == "HELP")
        {
            printHelp(out);
            return true;
        }

        // ── SET key value [EX seconds] ───────────────────────────────────────
        if (cmd == "SET")
        {
            if (tokens.size() < 3)
            {
                out << "(error) Usage: SET <key> <value> [EX <seconds>]\n";
                return true;
            }

            long long ttl = 0;
            if (tokens.size() >= 5 && toUpper(tokens[3]) == "EX")
            {
                try   { ttl = std::stoll(tokens[4]); }
                catch (...) { out << "(error) EX value must be an integer\n"; return true; }
                if (ttl <= 0) { out << "(error) EX must be > 0\n"; return true; }
            }

            store_.set(tokens[1], tokens[2], ttl);
            out << "OK\n";
            return true;
        }

        // ── GET key ──────────────────────────────────────────────────────────
        if (cmd == "GET")
        {
            if (tokens.size() < 2)
            {
                out << "(error) Usage: GET <key>\n";
                return true;
            }
            auto val = store_.get(tokens[1]);
            if (val)
                out << *val << "\n";
            else
                out << "(nil)\n";
            return true;
        }

        // ── DEL key ──────────────────────────────────────────────────────────
        if (cmd == "DEL" || cmd == "DELETE")
        {
            if (tokens.size() < 2)
            {
                out << "(error) Usage: DEL <key>\n";
                return true;
            }
            bool removed = store_.del(tokens[1]);
            out << (removed ? "(integer) 1\n" : "(integer) 0\n");
            return true;
        }

        // ── EXISTS key ───────────────────────────────────────────────────────
        if (cmd == "EXISTS")
        {
            if (tokens.size() < 2)
            {
                out << "(error) Usage: EXISTS <key>\n";
                return true;
            }
            out << (store_.exists(tokens[1]) ? "(integer) 1\n" : "(integer) 0\n");
            return true;
        }

        // ── TTL key ──────────────────────────────────────────────────────────
        if (cmd == "TTL")
        {
            if (tokens.size() < 2)
            {
                out << "(error) Usage: TTL <key>\n";
                return true;
            }
            long long t = store_.ttl(tokens[1]);
            out << "(integer) " << t << "\n";
            return true;
        }

        // ── SIZE ─────────────────────────────────────────────────────────────
        if (cmd == "SIZE")
        {
            out << "(integer) " << store_.size() << "\n";
            return true;
        }

        // ── SAVE [filepath] ──────────────────────────────────────────────────
        if (cmd == "SAVE")
        {
            std::string path = tokens.size() >= 2 ? tokens[1]
                                                   : "snapshots/snapshot.json";
            store_.save(path);
            out << "OK  (saved to " << path << ")\n";
            return true;
        }

        // ── LOAD [filepath] ──────────────────────────────────────────────────
        if (cmd == "LOAD")
        {
            std::string path = tokens.size() >= 2 ? tokens[1]
                                                   : "snapshots/snapshot.json";
            store_.load(path);
            out << "OK  (loaded from " << path << ")\n";
            return true;
        }

        out << "(error) Unknown command '" << tokens[0] << "'.  Type HELP.\n";
    }
    catch (const std::exception& e)
    {
        out << "(error) " << e.what() << "\n";
    }

    return true;
}
