#include <iostream>
#include <iomanip>
#include <string>

#include "furadb/common/config.h"
#include "furadb/storage/disk_manager.h"
#include "furadb/buffer/buffer_pool_manager.h"

#include "furadb/parser/lexer.h"
#include "furadb/parser/parser.h"

#include "furadb/catalog/catalog_manager.h"
#include "furadb/execution/execution_engine.h"

namespace {

void PrintResult(
    const furadb::ExecutionResult& result
) {

    if (!result.success) {

        std::cout << "ERROR: "
                  << result.message << '\n';

        return;
    }

    if (!result.columns.empty()) {

        for (const auto& column : result.columns) {
            std::cout << std::setw(16) << column;
        }

        std::cout << '\n';

        for (const auto& row : result.rows) {

            for (const auto& value : row) {

                std::visit(
                    [](const auto& item) {
                        std::cout << std::setw(16) << item;
                    },
                    value
                );
            }

            std::cout << '\n';
        }
    }

    std::cout << result.message << "\n\n";
}

}

int main() {

    try {

        furadb::DatabaseConfig config;

        furadb::DiskManager disk_manager(
            config.database_path + "/furadb.db"
        );

        furadb::BufferPoolManager buffer_pool(
            config.buffer_pool_size,
            &disk_manager
        );

        furadb::CatalogManager catalog(
            &buffer_pool
        );

        furadb::ExecutionEngine engine(
            &catalog
        );

        std::cout << "FuraDB SQL Engine Started\n";
        std::cout << "Type EXIT to quit.\n\n";

        std::string query;

        while (true) {

            std::cout << "furadb> ";

            if (!std::getline(std::cin, query)) {
                break;
            }

            if (query == "EXIT" || query == "exit") {
                break;
            }

            try {

                furadb::Lexer lexer(query);

                furadb::Parser parser(
                    lexer.Tokenize()
                );

                auto statement = parser.Parse();

                auto result = engine.Execute(
                    statement.get()
                );

                PrintResult(result);

            }
            catch (const std::exception& e) {

                std::cout << "SQL Error: "
                          << e.what() << "\n\n";
            }
        }

        buffer_pool.FlushAllPages();

        disk_manager.Sync();

        std::cout << "FuraDB shutdown complete.\n";

    }
    catch (const std::exception& e) {

        std::cerr << "Fatal Error: "
                  << e.what() << '\n';

        return 1;
    }

    return 0;
}