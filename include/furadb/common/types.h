#pragma once

#include <cstdint>

namespace furadb {

// Database page identifier
using PageId = uint32_t;

// Buffer pool frame identifier
using FrameId = uint32_t;

// Log Sequence Number
using LSN = uint64_t;

// Transaction identifier
using TransactionId = uint64_t;

// Table identifier
using TableId = uint32_t;

// Index identifier
using IndexId = uint32_t;

// Byte offset
using Offset = uint16_t;

}