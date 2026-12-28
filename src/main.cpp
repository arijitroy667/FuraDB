#include <iostream>
#include <cstring>

#include "furadb/common/config.h"
#include "furadb/storage/disk_manager.h"
#include "furadb/buffer/buffer_pool_manager.h"

int main() {

    try {

        furadb::DatabaseConfig config;

        furadb::DiskManager disk_manager(
            config.database_path + "/furadb.db"
        );

        furadb::BufferPoolManager buffer_pool(
            3,
            &disk_manager
        );

        std::cout << "FuraDB Engine Started\n\n";

        // Allocate a new page.

        furadb::PageId page_id;

        furadb::Page* page =
            buffer_pool.NewPage(&page_id);

        if (page == nullptr) {
            throw std::runtime_error(
                "Failed to allocate buffer frame"
            );
        }

        std::cout << "Allocated Page: "
                  << page_id << '\n';

        // Write data into the page.

        const char* message = "Hello from FuraDB!";

        std::memcpy(
            page->GetData(),
            message,
            std::strlen(message) + 1
        );

        // Release page and mark dirty.

        buffer_pool.UnpinPage(page_id, true);

        std::cout << "Page modified successfully.\n";

        // Flush the page.

        buffer_pool.FlushPage(page_id);

        std::cout << "Page flushed to disk.\n";

        // Fetch the page again.

        furadb::Page* fetched_page =
            buffer_pool.FetchPage(page_id);

        if (fetched_page == nullptr) {
            throw std::runtime_error(
                "Failed to fetch page"
            );
        }

        std::cout << "Data retrieved: "
                  << fetched_page->GetData() << '\n';

        buffer_pool.UnpinPage(page_id, false);

        buffer_pool.FlushAllPages();

        disk_manager.Sync();

        std::cout << "\nFuraDB completed successfully.\n";

    }
    catch (const std::exception& e) {

        std::cerr << "Error: "
                  << e.what() << '\n';

        return 1;
    }

    return 0;
}