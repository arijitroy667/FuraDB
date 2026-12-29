#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>

#include "furadb/parser/ast.h"
#include "furadb/parser/lexer.h"
#include "furadb/parser/parser.h"

using namespace furadb;

std::unique_ptr<Statement> ParseSql(const std::string& sql) {
    Lexer lexer(sql);

    Parser parser(lexer.Tokenize());

    return parser.Parse();
}

int main() {

    // TEST 1: Lexer
    {
        Lexer lexer(
            "SELECT name FROM users WHERE age >= 18;"
        );

        auto tokens = lexer.Tokenize();

        assert(tokens.front().type == TokenType::SELECT);
        assert(tokens.back().type == TokenType::END_OF_FILE);
    }

    // TEST 2: SELECT
    {
        auto base = ParseSql(
            "SELECT name, age FROM users WHERE age >= 18;"
        );

        assert(base->type == StatementType::SELECT);

        auto* stmt = dynamic_cast<SelectStatement*>(base.get());

        assert(stmt != nullptr);
        assert(stmt->table_name == "users");
        assert(stmt->columns.size() == 2);
        assert(stmt->where != nullptr);
    }

    // TEST 3: INSERT
    {
        auto base = ParseSql(
            "INSERT INTO users VALUES (7, 'Arijit', 21);"
        );

        auto* stmt = dynamic_cast<InsertStatement*>(base.get());

        assert(stmt != nullptr);
        assert(stmt->table_name == "users");
        assert(stmt->values.size() == 3);
    }

    // TEST 4: DELETE
    {
        auto base = ParseSql(
            "DELETE FROM users WHERE id = 7;"
        );

        auto* stmt = dynamic_cast<DeleteStatement*>(base.get());

        assert(stmt != nullptr);
        assert(stmt->where != nullptr);
    }

    // TEST 5: CREATE TABLE
    {
        auto base = ParseSql(
            "CREATE TABLE users ("
            "id INT, "
            "name VARCHAR(100), "
            "age INTEGER"
            ");"
        );

        auto* stmt =
            dynamic_cast<CreateTableStatement*>(base.get());

        assert(stmt != nullptr);
        assert(stmt->columns.size() == 3);

        assert(stmt->columns[1].type == ColumnType::VARCHAR);

        assert(stmt->columns[1].varchar_length == 100);
    }

    // TEST 6: Invalid SQL
    {
        bool failed = false;

        try {
            ParseSql("SELECT FROM users;");
        } catch (const std::runtime_error&) {
            failed = true;
        }

        assert(failed);
    }

    std::cout << "All FuraDB parser tests passed.\n";

    return 0;
}