#include "furadb/catalog/catalog_manager.h"

#include <stdexcept>
#include <utility>

namespace furadb {

CatalogManager::CatalogManager(
    BufferPoolManager* buffer_pool
)
    : buffer_pool_(buffer_pool) {

    if (buffer_pool_ == nullptr) {
        throw std::invalid_argument(
            "Buffer pool cannot be null"
        );
    }
}

TableInfo* CatalogManager::CreateTable(
    const std::string& name,
    Schema schema
) {

    if (TableExists(name)) {
        return nullptr;
    }

    auto table = std::make_unique<TableInfo>(
        name,
        std::move(schema),
        buffer_pool_
    );

    TableInfo* result = table.get();

    tables_.emplace(name, std::move(table));

    return result;
}

TableInfo* CatalogManager::GetTable(
    const std::string& name
) {

    auto it = tables_.find(name);

    if (it == tables_.end()) {
        return nullptr;
    }

    return it->second.get();
}

bool CatalogManager::TableExists(
    const std::string& name
) const {

    return tables_.find(name) != tables_.end();
}

}