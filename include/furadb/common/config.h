#pragma once

#include <cstddef>
#include <string>

namespace furadb {

struct DatabaseConfig {

    std::string database_name = "furadb";

    std::string database_path = "./data";

    std::size_t buffer_pool_size = 100;

    std::size_t page_size = 4096;

    bool enable_logging = true;

};

}