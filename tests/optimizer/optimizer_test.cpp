#include "furadb/optimizer/query_plan.h"
#include "furadb/parser/lexer.h"
#include "furadb/parser/parser.h"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {
void Check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

std::unique_ptr<furadb::Statement> Parse(const std::string& sql) {
    furadb::Lexer lexer(sql);
    furadb::Parser parser(lexer.Tokenize());
    return parser.Parse();
}
}

int main() {
    using namespace furadb;
    Schema schema({Column{"id", TypeId::INT32, 0},
                   Column{"age", TypeId::INT32, 0},
                   Column{"name", TypeId::VARCHAR, 40}});
    QueryOptimizer optimizer;

    {
        auto statement = Parse("SELECT name, id FROM people WHERE age >= 18 AND id < 100;");
        auto* select = dynamic_cast<SelectStatement*>(statement.get());
        Check(select != nullptr, "parser returns SELECT statement");
        const auto plan = optimizer.OptimizeSelect(*select, schema);
        Check(plan.projection.size() == 2, "projection has two columns");
        Check(plan.output_columns[0] == "name" && plan.output_columns[1] == "id",
              "projection order is preserved");
        Check(!plan.predicate_is_constant, "row-dependent predicate remains dynamic");
        Check(plan.predicate(Row{int64_t{7}, int64_t{20}, std::string("Ada")}),
              "compiled predicate accepts matching row");
        Check(!plan.predicate(Row{int64_t{101}, int64_t{20}, std::string("Ada")}),
              "compiled predicate rejects nonmatching row");
    }

    {
        auto statement = Parse("SELECT id FROM people WHERE 1 = 0 OR age > 1000;");
        auto* select = dynamic_cast<SelectStatement*>(statement.get());
        Check(select != nullptr, "constant-fold query parsed");
        const auto plan = optimizer.OptimizeSelect(*select, schema);
        Check(!plan.predicate_is_constant, "partially constant predicate retains row dependency");
        Check(!plan.predicate(Row{int64_t{1}, int64_t{20}, std::string("Ada")}),
              "constant false OR row false is false");
    }

    {
        auto statement = Parse("SELECT id FROM people WHERE 1 = 0 AND age > 10;");
        auto* select = dynamic_cast<SelectStatement*>(statement.get());
        Check(select != nullptr, "false predicate query parsed");
        const auto plan = optimizer.OptimizeSelect(*select, schema);
        Check(plan.predicate_is_constant && !plan.constant_predicate_value,
              "false AND expression is folded to false");
    }

    {
        auto statement = Parse("SELECT missing FROM people;");
        auto* select = dynamic_cast<SelectStatement*>(statement.get());
        Check(select != nullptr, "unknown-column query parsed");
        bool threw = false;
        try { (void)optimizer.OptimizeSelect(*select, schema); }
        catch (const std::runtime_error&) { threw = true; }
        Check(threw, "unknown projection column rejected during optimization");
    }

    std::cout << "Optimizer tests passed\n";
    return EXIT_SUCCESS;
}
