#ifndef PS4_SAVE_STORAGE_H
#define PS4_SAVE_STORAGE_H

#include <stddef.h>

namespace PS4SaveStorage
{
// Operates on an existing, writable, trusted mount directory. The mount owner
// must serialize operations and exclude other writers (including recovery).
// This layer does not mount SaveData, select a user, or encrypt game data.
enum Result
{
    OK, InvalidArgument, NotFound, Busy, BufferTooSmall, Corrupt, IOError,
    CommitUncertain // rename succeeded; directory sync failed
};

// A logical record name is 1..64 ASCII alphanumeric, '_' or '-' characters.
// Stage creates a new pending file; Commit atomically replaces the record.
// Recover discards an uncommitted pending file and never promotes it.
// Payloads are limited to 16 MiB. CRC detects accidental corruption only.
Result Stage( const char *root, const char *name, const void *data, size_t size );
Result Commit( const char *root, const char *name );
Result Recover( const char *root, const char *name );
// Output is usable only on OK. On BufferTooSmall, size receives required bytes.
Result Read( const char *root, const char *name, void *data, size_t capacity, size_t *size );
}
#endif
