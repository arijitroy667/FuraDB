#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "furadb/catalog/schema.h"
#include "furadb/storage/table_heap.h"

namespace furadb {

struct TableInfo {

    std::string name;

    Schema schema;

    std::unique_ptr<TableHeap> heap;

    TableInfo(
        std::string table_name,
        Schema table_schema,
        BufferPoolManager* buffer_pool
    )
        : name(std::move(table_name)),
          schema(std::move(table_schema)),
          heap(std::make_unique<TableHeap>(buffer_pool)) {}

};

class CatalogManager {

public:

    explicit CatalogManager(BufferPoolManager* buffer_pool);

    TableInfo* CreateTable(
        const std::string& name,
        Schema schema
    );

    TableInfo* GetTable(
        const std::string& name
    );

    bool TableExists(
        const std::string& name
    ) const;

private:

    BufferPoolManager* buffer_pool_;

    std::unordered_map<
        std::string,
        std::unique_ptr<TableInfo>
    > tables_;

};

}