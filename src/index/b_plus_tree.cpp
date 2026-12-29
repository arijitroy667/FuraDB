#include "furadb/index/b_plus_tree.h"

#include "furadb/buffer/buffer_pool_manager.h"
#include "furadb/storage/page.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>

namespace furadb {
namespace {

struct MetadataPage {
    uint32_t magic;
    uint32_t version;
    PageId root_page_id;
};

constexpr uint32_t kMetadataMagic = 0x46555241;  // "FURA"
constexpr uint32_t kMetadataVersion = 1;

template <typename T>
T ReadValue(const char* data, std::size_t offset) {
    T value{};
    std::memcpy(&value, data + offset, sizeof(T));
    return value;
}

template <typename T>
void WriteValue(char* data, std::size_t offset, const T& value) {
    std::memcpy(data + offset, &value, sizeof(T));
}

}  // namespace

std::size_t BPlusTree::LeafEntryOffset(uint16_t index) {
    return sizeof(BPlusTreeNodeHeader) +
           static_cast<std::size_t>(index) * (sizeof(int32_t) + sizeof(RID));
}

std::size_t BPlusTree::InternalKeyOffset(uint16_t index) {
    return sizeof(BPlusTreeNodeHeader) +
           sizeof(PageId) +
           static_cast<std::size_t>(index) * (sizeof(int32_t) + sizeof(PageId));
}

std::size_t BPlusTree::InternalChildOffset(uint16_t index) {
    return sizeof(BPlusTreeNodeHeader) +
           static_cast<std::size_t>(index) * (sizeof(int32_t) + sizeof(PageId));
}

BPlusTree::BPlusTree(BufferPoolManager* buffer_pool)
    : buffer_pool_(buffer_pool) {
    if (buffer_pool_ == nullptr) {
        throw std::invalid_argument("BPlusTree requires a BufferPoolManager");
    }

    Page* metadata = buffer_pool_->NewPage(&metadata_page_id_);
    if (metadata == nullptr) {
        throw std::runtime_error("Unable to allocate B+ tree metadata page");
    }

    std::memset(metadata->GetData(), 0, PAGE_SIZE);
    MetadataPage meta{kMetadataMagic, kMetadataVersion, INVALID_PAGE_ID};
    std::memcpy(metadata->GetData(), &meta, sizeof(meta));
    if (!buffer_pool_->UnpinPage(metadata_page_id_, true)) {
        throw std::runtime_error("Unable to unpin B+ tree metadata page");
    }
    root_page_id_ = INVALID_PAGE_ID;
}

BPlusTree::BPlusTree(BufferPoolManager* buffer_pool, PageId metadata_page_id)
    : buffer_pool_(buffer_pool), metadata_page_id_(metadata_page_id) {
    if (buffer_pool_ == nullptr) {
        throw std::invalid_argument("BPlusTree requires a BufferPoolManager");
    }
    LoadRootPageId();
}

void BPlusTree::LoadRootPageId() {
    Page* page = buffer_pool_->FetchPage(metadata_page_id_);
    if (page == nullptr) {
        throw std::runtime_error("Unable to fetch B+ tree metadata page");
    }

    MetadataPage meta{};
    std::memcpy(&meta, page->GetData(), sizeof(meta));
    buffer_pool_->UnpinPage(metadata_page_id_, false);

    if (meta.magic != kMetadataMagic || meta.version != kMetadataVersion) {
        throw std::runtime_error("Invalid FuraDB B+ tree metadata page");
    }
    root_page_id_ = meta.root_page_id;
}

void BPlusTree::PersistRootPageId() {
    Page* page = buffer_pool_->FetchPage(metadata_page_id_);
    if (page == nullptr) {
        throw std::runtime_error("Unable to fetch B+ tree metadata page for update");
    }

    MetadataPage meta{kMetadataMagic, kMetadataVersion, root_page_id_};
    std::memcpy(page->GetData(), &meta, sizeof(meta));
    if (!buffer_pool_->UnpinPage(metadata_page_id_, true)) {
        throw std::runtime_error("Unable to unpin updated B+ tree metadata page");
    }
}

PageId BPlusTree::GetRootPageId() const {
    return root_page_id_;
}

PageId BPlusTree::GetMetadataPageId() const {
    return metadata_page_id_;
}

bool BPlusTree::IsEmpty() const {
    return root_page_id_ == INVALID_PAGE_ID;
}

bool BPlusTree::ReadHeader(PageId page_id, BPlusTreeNodeHeader& header) {
    Page* page = buffer_pool_->FetchPage(page_id);
    if (page == nullptr) return false;
    std::memcpy(&header, page->GetData(), sizeof(header));
    buffer_pool_->UnpinPage(page_id, false);
    return header.type == NodeType::LEAF || header.type == NodeType::INTERNAL;
}

bool BPlusTree::WriteHeader(PageId page_id, const BPlusTreeNodeHeader& header) {
    Page* page = buffer_pool_->FetchPage(page_id);
    if (page == nullptr) return false;
    std::memcpy(page->GetData(), &header, sizeof(header));
    return buffer_pool_->UnpinPage(page_id, true);
}

bool BPlusTree::InitializeLeaf(PageId page_id, PageId parent_page_id) {
    Page* page = buffer_pool_->FetchPage(page_id);
    if (page == nullptr) return false;
    std::memset(page->GetData(), 0, PAGE_SIZE);
    BPlusTreeNodeHeader header{};
    header.type = NodeType::LEAF;
    header.max_size = BTREE_LEAF_MAX_SIZE;
    header.parent_page_id = parent_page_id;
    header.next_page_id = INVALID_PAGE_ID;
    std::memcpy(page->GetData(), &header, sizeof(header));
    return buffer_pool_->UnpinPage(page_id, true);
}

bool BPlusTree::InitializeInternal(PageId page_id, PageId parent_page_id) {
    Page* page = buffer_pool_->FetchPage(page_id);
    if (page == nullptr) return false;
    std::memset(page->GetData(), 0, PAGE_SIZE);
    BPlusTreeNodeHeader header{};
    header.type = NodeType::INTERNAL;
    header.max_size = BTREE_INTERNAL_MAX_SIZE;
    header.parent_page_id = parent_page_id;
    header.next_page_id = INVALID_PAGE_ID;
    std::memcpy(page->GetData(), &header, sizeof(header));
    return buffer_pool_->UnpinPage(page_id, true);
}

PageId BPlusTree::FindLeafPage(int32_t key) {
    PageId current = root_page_id_;

    while (current != INVALID_PAGE_ID) {
        Page* page = buffer_pool_->FetchPage(current);
        if (page == nullptr) return INVALID_PAGE_ID;

        BPlusTreeNodeHeader header{};
        std::memcpy(&header, page->GetData(), sizeof(header));

        if (header.type == NodeType::LEAF) {
            buffer_pool_->UnpinPage(current, false);
            return current;
        }

        if (header.type != NodeType::INTERNAL) {
            buffer_pool_->UnpinPage(current, false);
            return INVALID_PAGE_ID;
        }

        PageId child = ReadValue<PageId>(page->GetData(), InternalChildOffset(0));
        for (uint16_t i = 0; i < header.size; ++i) {
            const int32_t separator =
                ReadValue<int32_t>(page->GetData(), InternalKeyOffset(i));
            if (key < separator) break;
            child = ReadValue<PageId>(page->GetData(), InternalChildOffset(i + 1));
        }

        buffer_pool_->UnpinPage(current, false);
        current = child;
    }

    return INVALID_PAGE_ID;
}

bool BPlusTree::GetValue(int32_t key, RID& result) {
    if (IsEmpty()) return false;

    const PageId leaf_id = FindLeafPage(key);
    if (leaf_id == INVALID_PAGE_ID) return false;

    Page* page = buffer_pool_->FetchPage(leaf_id);
    if (page == nullptr) return false;

    BPlusTreeNodeHeader header{};
    std::memcpy(&header, page->GetData(), sizeof(header));

    bool found = false;
    for (uint16_t i = 0; i < header.size; ++i) {
        const std::size_t offset = LeafEntryOffset(i);
        const int32_t stored_key = ReadValue<int32_t>(page->GetData(), offset);
        if (stored_key == key) {
            std::memcpy(&result, page->GetData() + offset + sizeof(int32_t), sizeof(RID));
            found = true;
            break;
        }
        if (stored_key > key) break;
    }

    buffer_pool_->UnpinPage(leaf_id, false);
    return found;
}

bool BPlusTree::Insert(int32_t key, const RID& rid) {
    if (IsEmpty()) {
        PageId new_root = INVALID_PAGE_ID;
        Page* page = buffer_pool_->NewPage(&new_root);
        if (page == nullptr) return false;

        std::memset(page->GetData(), 0, PAGE_SIZE);
        BPlusTreeNodeHeader header{};
        header.type = NodeType::LEAF;
        header.size = 1;
        header.max_size = BTREE_LEAF_MAX_SIZE;
        header.parent_page_id = INVALID_PAGE_ID;
        header.next_page_id = INVALID_PAGE_ID;
        std::memcpy(page->GetData(), &header, sizeof(header));

        const std::size_t offset = LeafEntryOffset(0);
        WriteValue<int32_t>(page->GetData(), offset, key);
        std::memcpy(page->GetData() + offset + sizeof(int32_t), &rid, sizeof(RID));
        if (!buffer_pool_->UnpinPage(new_root, true)) return false;

        root_page_id_ = new_root;
        PersistRootPageId();
        return true;
    }

    const PageId leaf_id = FindLeafPage(key);
    if (leaf_id == INVALID_PAGE_ID) return false;

    Page* leaf = buffer_pool_->FetchPage(leaf_id);
    if (leaf == nullptr) return false;

    BPlusTreeNodeHeader header{};
    std::memcpy(&header, leaf->GetData(), sizeof(header));

    std::vector<std::pair<int32_t, RID>> entries;
    entries.reserve(header.size + 1);
    bool duplicate = false;

    for (uint16_t i = 0; i < header.size; ++i) {
        const std::size_t offset = LeafEntryOffset(i);
        const int32_t old_key = ReadValue<int32_t>(leaf->GetData(), offset);
        RID old_rid{};
        std::memcpy(&old_rid, leaf->GetData() + offset + sizeof(int32_t), sizeof(RID));
        if (old_key == key) duplicate = true;
        entries.emplace_back(old_key, old_rid);
    }
    buffer_pool_->UnpinPage(leaf_id, false);

    if (duplicate) return false;

    entries.emplace_back(key, rid);
    std::sort(entries.begin(), entries.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });

    if (entries.size() <= BTREE_LEAF_MAX_SIZE) {
        Page* target = buffer_pool_->FetchPage(leaf_id);
        if (target == nullptr) return false;
        std::memset(target->GetData() + sizeof(BPlusTreeNodeHeader), 0,
                    PAGE_SIZE - sizeof(BPlusTreeNodeHeader));
        header.size = static_cast<uint16_t>(entries.size());
        std::memcpy(target->GetData(), &header, sizeof(header));
        for (uint16_t i = 0; i < header.size; ++i) {
            const std::size_t offset = LeafEntryOffset(i);
            WriteValue<int32_t>(target->GetData(), offset, entries[i].first);
            std::memcpy(target->GetData() + offset + sizeof(int32_t),
                        &entries[i].second, sizeof(RID));
        }
        return buffer_pool_->UnpinPage(leaf_id, true);
    }

    PageId right_id = INVALID_PAGE_ID;
    Page* right = buffer_pool_->NewPage(&right_id);
    if (right == nullptr) return false;

    std::memset(right->GetData(), 0, PAGE_SIZE);
    BPlusTreeNodeHeader right_header{};
    right_header.type = NodeType::LEAF;
    right_header.max_size = BTREE_LEAF_MAX_SIZE;
    right_header.parent_page_id = header.parent_page_id;
    right_header.next_page_id = header.next_page_id;

    const std::size_t left_count = (entries.size() + 1) / 2;
    header.size = static_cast<uint16_t>(left_count);
    header.next_page_id = right_id;
    std::memcpy(right->GetData(), &right_header, sizeof(right_header));

    Page* left = buffer_pool_->FetchPage(leaf_id);
    if (left == nullptr) {
        buffer_pool_->UnpinPage(right_id, false);
        return false;
    }
    std::memset(left->GetData() + sizeof(BPlusTreeNodeHeader), 0,
                PAGE_SIZE - sizeof(BPlusTreeNodeHeader));
    std::memcpy(left->GetData(), &header, sizeof(header));

    right_header.size = static_cast<uint16_t>(entries.size() - left_count);
    std::memcpy(right->GetData(), &right_header, sizeof(right_header));

    for (uint16_t i = 0; i < header.size; ++i) {
        const std::size_t offset = LeafEntryOffset(i);
        WriteValue<int32_t>(left->GetData(), offset, entries[i].first);
        std::memcpy(left->GetData() + offset + sizeof(int32_t), &entries[i].second, sizeof(RID));
    }
    for (uint16_t i = 0; i < right_header.size; ++i) {
        const auto& entry = entries[left_count + i];
        const std::size_t offset = LeafEntryOffset(i);
        WriteValue<int32_t>(right->GetData(), offset, entry.first);
        std::memcpy(right->GetData() + offset + sizeof(int32_t), &entry.second, sizeof(RID));
    }

    const int32_t separator = entries[left_count].first;
    const bool left_ok = buffer_pool_->UnpinPage(leaf_id, true);
    const bool right_ok = buffer_pool_->UnpinPage(right_id, true);
    if (!left_ok || !right_ok) return false;

    const SplitResult parent_result = InsertIntoParent(leaf_id, separator, right_id);
    return !parent_result.split;
}

BPlusTree::SplitResult BPlusTree::InsertIntoParent(
    PageId left_page_id, int32_t separator, PageId right_page_id) {
    BPlusTreeNodeHeader left_header{};
    if (!ReadHeader(left_page_id, left_header)) {
        throw std::runtime_error("Cannot read left child header during split");
    }

    if (left_header.parent_page_id == INVALID_PAGE_ID) {
        PageId new_root_id = INVALID_PAGE_ID;
        Page* root = buffer_pool_->NewPage(&new_root_id);
        if (root == nullptr) throw std::runtime_error("Cannot allocate new B+ tree root");

        std::memset(root->GetData(), 0, PAGE_SIZE);
        BPlusTreeNodeHeader root_header{};
        root_header.type = NodeType::INTERNAL;
        root_header.size = 1;
        root_header.max_size = BTREE_INTERNAL_MAX_SIZE;
        root_header.parent_page_id = INVALID_PAGE_ID;
        root_header.next_page_id = INVALID_PAGE_ID;
        std::memcpy(root->GetData(), &root_header, sizeof(root_header));

        WriteValue<PageId>(root->GetData(), InternalChildOffset(0), left_page_id);
        WriteValue<int32_t>(root->GetData(), InternalKeyOffset(0), separator);
        WriteValue<PageId>(root->GetData(), InternalChildOffset(1), right_page_id);

        if (!buffer_pool_->UnpinPage(new_root_id, true)) {
            throw std::runtime_error("Cannot unpin new B+ tree root");
        }

        UpdateParent(left_page_id, new_root_id);
        UpdateParent(right_page_id, new_root_id);
        root_page_id_ = new_root_id;
        PersistRootPageId();
        return {};
    }

    const PageId parent_id = left_header.parent_page_id;
    Page* parent = buffer_pool_->FetchPage(parent_id);
    if (parent == nullptr) throw std::runtime_error("Cannot fetch B+ tree parent");

    BPlusTreeNodeHeader parent_header{};
    std::memcpy(&parent_header, parent->GetData(), sizeof(parent_header));

    std::vector<PageId> children;
    std::vector<int32_t> keys;
    children.reserve(parent_header.size + 2);
    keys.reserve(parent_header.size + 1);

    for (uint16_t i = 0; i <= parent_header.size; ++i) {
        children.push_back(ReadValue<PageId>(parent->GetData(), InternalChildOffset(i)));
    }
    for (uint16_t i = 0; i < parent_header.size; ++i) {
        keys.push_back(ReadValue<int32_t>(parent->GetData(), InternalKeyOffset(i)));
    }

    auto child_it = std::find(children.begin(), children.end(), left_page_id);
    if (child_it == children.end()) {
        buffer_pool_->UnpinPage(parent_id, false);
        throw std::runtime_error("Left child not found in parent during split");
    }
    const std::size_t child_pos = static_cast<std::size_t>(child_it - children.begin());
    children.insert(children.begin() + static_cast<std::ptrdiff_t>(child_pos + 1), right_page_id);
    keys.insert(keys.begin() + static_cast<std::ptrdiff_t>(child_pos), separator);

    if (keys.size() <= BTREE_INTERNAL_MAX_SIZE) {
        std::memset(parent->GetData() + sizeof(BPlusTreeNodeHeader), 0,
                    PAGE_SIZE - sizeof(BPlusTreeNodeHeader));
        parent_header.size = static_cast<uint16_t>(keys.size());
        std::memcpy(parent->GetData(), &parent_header, sizeof(parent_header));
        for (uint16_t i = 0; i < parent_header.size; ++i) {
            WriteValue<PageId>(parent->GetData(), InternalChildOffset(i), children[i]);
            WriteValue<int32_t>(parent->GetData(), InternalKeyOffset(i), keys[i]);
        }
        WriteValue<PageId>(parent->GetData(), InternalChildOffset(parent_header.size),
                           children[parent_header.size]);
        buffer_pool_->UnpinPage(parent_id, true);
        UpdateParent(right_page_id, parent_id);
        return {};
    }

    buffer_pool_->UnpinPage(parent_id, false);

    const std::size_t middle = keys.size() / 2;
    const int32_t promoted = keys[middle];

    PageId new_internal_id = INVALID_PAGE_ID;
    Page* new_internal = buffer_pool_->NewPage(&new_internal_id);
    if (new_internal == nullptr) throw std::runtime_error("Cannot allocate internal split page");

    std::memset(new_internal->GetData(), 0, PAGE_SIZE);
    BPlusTreeNodeHeader new_header{};
    new_header.type = NodeType::INTERNAL;
    new_header.size = static_cast<uint16_t>(keys.size() - middle - 1);
    new_header.max_size = BTREE_INTERNAL_MAX_SIZE;
    new_header.parent_page_id = parent_header.parent_page_id;
    new_header.next_page_id = INVALID_PAGE_ID;
    std::memcpy(new_internal->GetData(), &new_header, sizeof(new_header));

    Page* old_internal = buffer_pool_->FetchPage(parent_id);
    if (old_internal == nullptr) {
        buffer_pool_->UnpinPage(new_internal_id, false);
        throw std::runtime_error("Cannot refetch internal node for split");
    }

    parent_header.size = static_cast<uint16_t>(middle);
    std::memset(old_internal->GetData() + sizeof(BPlusTreeNodeHeader), 0,
                PAGE_SIZE - sizeof(BPlusTreeNodeHeader));
    std::memcpy(old_internal->GetData(), &parent_header, sizeof(parent_header));

    for (uint16_t i = 0; i < parent_header.size; ++i) {
        WriteValue<PageId>(old_internal->GetData(), InternalChildOffset(i), children[i]);
        WriteValue<int32_t>(old_internal->GetData(), InternalKeyOffset(i), keys[i]);
    }
    WriteValue<PageId>(old_internal->GetData(), InternalChildOffset(parent_header.size),
                       children[middle]);

    for (uint16_t i = 0; i < new_header.size; ++i) {
        const std::size_t key_index = middle + 1 + i;
        WriteValue<PageId>(new_internal->GetData(), InternalChildOffset(i),
                           children[key_index]);
        WriteValue<int32_t>(new_internal->GetData(), InternalKeyOffset(i),
                            keys[key_index]);
    }
    WriteValue<PageId>(new_internal->GetData(), InternalChildOffset(new_header.size),
                       children.back());

    buffer_pool_->UnpinPage(parent_id, true);
    buffer_pool_->UnpinPage(new_internal_id, true);

    for (std::size_t i = 0; i <= middle; ++i) UpdateParent(children[i], parent_id);
    for (std::size_t i = middle + 1; i < children.size(); ++i) {
        UpdateParent(children[i], new_internal_id);
    }

    return InsertIntoParent(parent_id, promoted, new_internal_id);
}

bool BPlusTree::UpdateParent(PageId child_page_id, PageId parent_page_id) {
    Page* child = buffer_pool_->FetchPage(child_page_id);
    if (child == nullptr) return false;

    BPlusTreeNodeHeader header{};
    std::memcpy(&header, child->GetData(), sizeof(header));
    header.parent_page_id = parent_page_id;
    std::memcpy(child->GetData(), &header, sizeof(header));
    return buffer_pool_->UnpinPage(child_page_id, true);
}

bool BPlusTree::RemoveFromLeaf(PageId leaf_page_id, int32_t key) {
    Page* page = buffer_pool_->FetchPage(leaf_page_id);
    if (page == nullptr) return false;

    BPlusTreeNodeHeader header{};
    std::memcpy(&header, page->GetData(), sizeof(header));

    std::vector<std::pair<int32_t, RID>> entries;
    entries.reserve(header.size);
    bool removed = false;

    for (uint16_t i = 0; i < header.size; ++i) {
        const std::size_t offset = LeafEntryOffset(i);
        const int32_t old_key = ReadValue<int32_t>(page->GetData(), offset);
        RID old_rid{};
        std::memcpy(&old_rid, page->GetData() + offset + sizeof(int32_t), sizeof(RID));
        if (old_key == key) {
            removed = true;
        } else {
            entries.emplace_back(old_key, old_rid);
        }
    }

    if (removed) {
        std::memset(page->GetData() + sizeof(BPlusTreeNodeHeader), 0,
                    PAGE_SIZE - sizeof(BPlusTreeNodeHeader));
        header.size = static_cast<uint16_t>(entries.size());
        std::memcpy(page->GetData(), &header, sizeof(header));
        for (uint16_t i = 0; i < header.size; ++i) {
            const std::size_t offset = LeafEntryOffset(i);
            WriteValue<int32_t>(page->GetData(), offset, entries[i].first);
            std::memcpy(page->GetData() + offset + sizeof(int32_t),
                        &entries[i].second, sizeof(RID));
        }
    }

    buffer_pool_->UnpinPage(leaf_page_id, removed);
    return removed;
}

bool BPlusTree::Remove(int32_t key) {
    if (IsEmpty()) return false;
    const PageId leaf_id = FindLeafPage(key);
    if (leaf_id == INVALID_PAGE_ID) return false;

    if (!RemoveFromLeaf(leaf_id, key)) return false;

    // This first implementation removes entries but does not rebalance underfull
    // nodes. It safely collapses the root only when it is an empty leaf.
    BPlusTreeNodeHeader header{};
    if (!ReadHeader(root_page_id_, header)) return true;
    if (header.type == NodeType::LEAF && header.size == 0) {
        root_page_id_ = INVALID_PAGE_ID;
        PersistRootPageId();
    }
    return true;
}

std::vector<std::pair<int32_t, RID>> BPlusTree::ScanAll() {
    std::vector<std::pair<int32_t, RID>> result;
    if (IsEmpty()) return result;

    PageId current = root_page_id_;
    BPlusTreeNodeHeader header{};

    // Find the leftmost leaf by following child zero from the root.
    current = root_page_id_;
    while (current != INVALID_PAGE_ID) {
        Page* page = buffer_pool_->FetchPage(current);
        if (page == nullptr) return result;
        std::memcpy(&header, page->GetData(), sizeof(header));
        if (header.type == NodeType::LEAF) {
            const PageId leaf_id = current;
            const PageId next = header.next_page_id;
            for (uint16_t i = 0; i < header.size; ++i) {
                const std::size_t offset = LeafEntryOffset(i);
                const int32_t key = ReadValue<int32_t>(page->GetData(), offset);
                RID rid{};
                std::memcpy(&rid, page->GetData() + offset + sizeof(int32_t), sizeof(RID));
                result.emplace_back(key, rid);
            }
            buffer_pool_->UnpinPage(leaf_id, false);
            current = next;
            continue;
        }
        if (header.type != NodeType::INTERNAL) {
            buffer_pool_->UnpinPage(current, false);
            return result;
        }
        const PageId child = ReadValue<PageId>(page->GetData(), InternalChildOffset(0));
        buffer_pool_->UnpinPage(current, false);
        current = child;
    }

    return result;
}

}  // namespace furadb
