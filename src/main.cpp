#include <iostream>

#include "furadb/common/constants.h"
#include "furadb/common/config.h"
#include "furadb/common/types.h"

int main() {

    furadb::DatabaseConfig config;

    std::cout << "============================\n";
    std::cout << "       FuraDB ENGINE        \n";
    std::cout << "============================\n";

    std::cout << "Database Name: "
              << config.database_name << '\n';

    std::cout << "Database Path: "
              << config.database_path << '\n';

    std::cout << "Buffer Pool Size: "
              << config.buffer_pool_size << '\n';

    std::cout << "Page Size: "
              << furadb::PAGE_SIZE << " bytes\n";

    return 0;
}