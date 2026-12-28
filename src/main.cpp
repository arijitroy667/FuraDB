#include <iostream>
#include <array>
#include <cstring>

#include "furadb/common/constants.h"
#include "furadb/common/config.h"
#include "furadb/storage/disk_manager.h"

int main() {

    furadb::DatabaseConfig config;

    std::cout << "============================\n";
    std::cout << "       FuraDB ENGINE        \n";
    std::cout << "============================\n";

    try {

        furadb::DiskManager disk_manager(
            config.database_path + "/furadb.db"
        );

        std::cout << "\nDatabase opened successfully.\n";

        // Allocate a new page.
        furadb::PageId page_id = disk_manager.AllocatePage();

        std::cout << "Allocated Page ID: "
                  << page_id << '\n';

        // Prepare page data.
        std::array<char, furadb::PAGE_SIZE> write_buffer{};

        const char* message = "Hello from furaDB!";

        std::memcpy(
            write_buffer.data(),
            message,
            std::strlen(message) + 1
        );

        // Write page to disk.
        disk_manager.WritePage(
            page_id,
            write_buffer.data()
        );

        std::cout << "Page written successfully.\n";

        // Read page from disk.
        std::array<char, furadb::PAGE_SIZE> read_buffer{};

        disk_manager.ReadPage(
            page_id,
            read_buffer.data()
        );

        std::cout << "Data read from disk: "
                  << read_buffer.data() << '\n';

        // Synchronize changes.
        disk_manager.Sync();

        std::cout << "Database synchronized.\n";

        std::cout << "Total pages: "
                  << disk_manager.GetNumPages() << '\n';

    }
    catch (const std::exception& e) {

        std::cerr << "furaDB Error: "
                  << e.what() << '\n';

        return 1;
    }

    return 0;
}