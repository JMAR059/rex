#include <sstream>

#include "db.h"
#include "lexer.h"
#include "parser.h"
#include "engine.h"

static void report_error(const std::string &line, size_t offset, size_t len) {
    std::cout << "| " << line << std::endl;
    std::cout << "|-" << std::string(offset, '-');
    std::cout << std::string(len, '^') << " Here";
}

#ifndef __EMSCRIPTEN__
int main(int argc, char *argv[]) {
    if (argc < 3 || ((argc-1)&1) == 1) {
        std::cout << "Usage: " << argv[0] << " TableName input.csv [<TableName2> <input2.csv>]+" << std::endl;
        return 1;
    }

    Engine engine;
    for (int n = 1; n + 1 < argc; n += 2) {
        std::ifstream input;
        input.open(argv[n + 1]);
        if (!input.good()) {
            std::cout << "Failed to open file: " << argv[n + 1] << std::endl;
            return 1;
        }
        Table *tb = new Table(argv[n]);
        tb->addFromCSV(&input);
        engine.tables[tb->name] = tb;
    }

    std::string line = "";
    while (1) {
        // Print table
        engine.print();

        // Get the next command
        line = "";
        while (line == "") {
            std::cout << "> ";
            if (!std::getline(std::cin, line)) {
                // Ctrl-D / EOL
                std::cout << std::endl;
                line = "exit";
                break;
            }
        }
        // Exit command
        if (line == "exit") break;

        std::cout << "Running: '" << line << "'" << std::endl;

        // Lex
        int fail_index = 0;
        std::vector<Token> tokens = lex(line, fail_index);
        if (tokens.size() == 0) {
            report_error(line, fail_index, 1);
            std::cout << std::endl;
            continue;
        }
        std::cout << "Lexed: ";
        for (const auto &t : tokens) {
            t.print();
            std::cout << ", ";
        }
        std::cout << std::endl;

        // Parse
        std::cout << std::endl;
        Parser parser;
        Node ast = parser.parse(tokens);
        if (ast == nullptr) {
            std::cout << "Failed to parse!" << std::endl;
            for (ParseError &perr : parser.errors) {
                size_t size = perr.token.start;
                size_t len = std::max(
                    perr.token.end - perr.token.start,
                    (size_t) 1
                );
                if (perr.token.tt == TokenType::End) {
                    size = line.size();
                    len = 1;
                }
                std::cout << "Error: " << perr.error_msg << std::endl;
                report_error(line, size, len);
                if (perr.token.tt == TokenType::End) {
                    std::cout << " (at end of line)";
                }
                std::cout << std::endl << std::endl;
            }
            continue;
        }
        ast->print();
        std::cout << std::endl;

        // Run
        if (!engine.run_node(ast.get(), true)) {
            std::cout << "Failed to run!" << std::endl;
            for (EngineError &err : engine.errors) {
                std::cout << "Runtime Error: " << err.msg << std::endl;
            }
            continue;
        }
    }
}
#else

Engine *GLOBAL_engine = NULL;

static std::ostringstream &get_local_stream() {
    static std::ostringstream local;
    return local;
}

/*
    Adds a table, replaces a table of the name is the same
    - name: The name of the table
    - contents: The CSV data of the table, first line is attr names
    - returns false on failure and the error message is printed
*/
extern "C" bool bridge_addTable(char *name, char *contents) {
    Table *tb = new Table(name);
    std::string errbuf = tb->addFromCSVString(contents);
    if (errbuf.size() != 0) {
        get_local_stream().str("");
        std::cout << errbuf << std::endl;
        return false;
    }
    if (GLOBAL_engine->tables.contains(tb->name)) {
        delete GLOBAL_engine->tables[tb->name];
    }
    std::cout << "Added table: " << name << std::endl;
    GLOBAL_engine->tables[tb->name] = tb;
    return true;
}

/*
    Runs a query
    - query: The query to run
    - returns:
      - true: success, the result is printed
      - false: failure, the error message is printed
*/
extern "C" bool bridge_run_query(char *query) {
    get_local_stream().str("");

    // Lex
    int fail_index = 0;
    std::vector<Token> tokens = lex(query, fail_index);
    if (tokens.size() == 0) {
        report_error(query, fail_index, 1);
        std::cout << std::endl;
        return false;
    }

    // Parse
    Parser parser;
    Node ast = parser.parse(tokens);
    if (ast == nullptr) {
        for (ParseError &perr : parser.errors) {
            size_t size = perr.token.start;
            size_t len = std::max(
                perr.token.end - perr.token.start,
                (size_t) 1
            );
            if (perr.token.tt == TokenType::End) {
                size = strlen(query);
                len = 1;
            }
            std::cout << "Error: " << perr.error_msg << std::endl;
            report_error(query, size, len);
            if (perr.token.tt == TokenType::End) {
                std::cout << " (at end of query)";
            }
            std::cout << std::endl;
        }
        return false;
    }

    // Run
    if (!GLOBAL_engine->run_node(ast.get(), true)) {
        for (EngineError &err : GLOBAL_engine->errors) {
            std::cout << "Runtime Error: " << err.msg << std::endl;
        }
        return false;
    }

    return true;
}

/* Return the printed result */
extern "C" const char *bridge_get_result() {
    static std::string str = "";
    str = get_local_stream().str();
    std::cerr << "Got: " << str << std::endl;
    return str.c_str();
}

// Init the engine
int main() {
    // Remap
    // cerr -> cout (console.log)
    // cout -> local buf (for 'Result' box)
    std::cerr.rdbuf(std::cout.rdbuf());
    std::cout.rdbuf(get_local_stream().rdbuf());

    // Start the engine
    GLOBAL_engine = new Engine();
    std::cerr << "Rex engine init!" << std::endl;
}
#endif
