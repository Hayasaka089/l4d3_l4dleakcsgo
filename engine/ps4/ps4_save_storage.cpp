#include "ps4_save_storage.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

namespace PS4SaveStorage
{
namespace
{
const size_t kMaxPayload = 16u * 1024u * 1024u;
const size_t kHeaderSize = 12;
struct Paths
{
    char finalPath[1024];
    char pendingPath[1024];
};

bool MakePaths( const char *root, const char *name, Paths &paths )
{
    if ( !root || root[0] != '/' || !name ) return false;
    size_t n = 0;
    for ( ; name[n]; ++n )
    {
        const char c = name[n];
        if ( n == 64 || !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) ||
            ( c >= '0' && c <= '9' ) || c == '_' || c == '-' ) ) return false;
    }
    if ( !n ) return false;
    const int a = snprintf( paths.finalPath, sizeof(paths.finalPath), "%s/%s.save", root, name );
    const int b = snprintf( paths.pendingPath, sizeof(paths.pendingPath), "%s/%s.pending", root, name );
    return a > 0 && b > 0 && size_t(a) < sizeof(paths.finalPath) && size_t(b) < sizeof(paths.pendingPath);
}

uint32_t CRC( uint32_t crc, const void *data, size_t size )
{
    const unsigned char *p = static_cast<const unsigned char *>(data);
    while ( size-- )
    {
        crc ^= *p++;
        for ( int i = 0; i < 8; ++i ) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return crc;
}

void Put32( unsigned char *p, uint32_t n )
{
    for ( int i = 0; i < 4; ++i ) p[i] = static_cast<unsigned char>(n >> (i * 8));
}
uint32_t Get32( const unsigned char *p )
{
    uint32_t n = 0;
    for ( int i = 0; i < 4; ++i ) n |= uint32_t(p[i]) << (i * 8);
    return n;
}
bool WriteAll( int fd, const void *data, size_t size )
{
    const unsigned char *p = static_cast<const unsigned char *>(data);
    while ( size )
    {
        const ssize_t n = write(fd, p, size);
        if ( n < 0 && errno == EINTR ) continue;
        if ( n <= 0 ) return false;
        p += n; size -= size_t(n);
    }
    return true;
}
Result ReadAll( int fd, void *data, size_t size )
{
    unsigned char *p = static_cast<unsigned char *>(data);
    while ( size )
    {
        const ssize_t n = read(fd, p, size);
        if ( n < 0 && errno == EINTR ) continue;
        if ( n < 0 ) return IOError;
        if ( n == 0 ) return Corrupt;
        p += n; size -= size_t(n);
    }
    return OK;
}
bool Sync( int fd )
{
    int rc;
    do { rc = fsync(fd); } while ( rc < 0 && errno == EINTR );
    return rc == 0;
}
bool SyncRoot( const char *root )
{
    const int fd = open(root, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if ( fd < 0 ) return false;
    const bool ok = Sync(fd);
    return close(fd) == 0 && ok;
}
Result Inspect( int fd, size_t *length, uint32_t *checksum )
{
    struct stat st;
    if ( fstat(fd, &st) != 0 ) return IOError;
    if ( !S_ISREG(st.st_mode) ) return Corrupt;
    unsigned char header[kHeaderSize];
    Result result = ReadAll(fd, header, sizeof(header));
    if ( result != OK ) return result;
    if ( memcmp(header, "SPS1", 4) != 0 ) return Corrupt;
    *length = Get32(header + 4);
    *checksum = Get32(header + 8);
    if ( *length > kMaxPayload || st.st_size != off_t(kHeaderSize + *length) ) return Corrupt;
    return OK;
}
Result VerifyPending( const char *path )
{
    const int fd = open(path, O_RDWR | O_NOFOLLOW | O_NONBLOCK);
    if ( fd < 0 ) return errno == ENOENT ? NotFound : IOError;
    size_t remaining = 0;
    uint32_t expected = 0, crc = 0xffffffffu;
    Result result = Inspect(fd, &remaining, &expected);
    unsigned char chunk[4096];
    while ( result == OK && remaining )
    {
        const size_t count = remaining < sizeof(chunk) ? remaining : sizeof(chunk);
        result = ReadAll(fd, chunk, count);
        if ( result == OK ) crc = CRC(crc, chunk, count);
        remaining -= count;
    }
    if ( result == OK && (crc ^ 0xffffffffu) != expected ) result = Corrupt;
    if ( result == OK && !Sync(fd) ) result = IOError;
    if ( close(fd) != 0 && result == OK ) result = IOError;
    return result;
}
}

Result Stage( const char *root, const char *name, const void *data, size_t size )
{
    Paths paths;
    if ( !MakePaths(root, name, paths) || size > kMaxPayload || (size && !data) ) return InvalidArgument;
    const int fd = open(paths.pendingPath, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if ( fd < 0 ) return errno == EEXIST ? Busy : IOError;
    unsigned char header[kHeaderSize];
    memcpy(header, "SPS1", 4);
    Put32(header + 4, uint32_t(size));
    Put32(header + 8, CRC(0xffffffffu, data, size) ^ 0xffffffffu);
    bool ok = WriteAll(fd, header, sizeof(header)) && WriteAll(fd, data, size) && Sync(fd);
    if ( close(fd) != 0 ) ok = false;
    if ( !ok ) { unlink(paths.pendingPath); return IOError; }
    return OK;
}

Result Commit( const char *root, const char *name )
{
    Paths paths;
    if ( !MakePaths(root, name, paths) ) return InvalidArgument;
    const Result result = VerifyPending(paths.pendingPath);
    if ( result != OK ) return result;
    if ( rename(paths.pendingPath, paths.finalPath) != 0 ) return IOError;
    return SyncRoot(root) ? OK : CommitUncertain;
}

Result Recover( const char *root, const char *name )
{
    Paths paths;
    if ( !MakePaths(root, name, paths) ) return InvalidArgument;
    if ( unlink(paths.pendingPath) != 0 && errno != ENOENT ) return IOError;
    return SyncRoot(root) ? OK : IOError;
}

Result Read( const char *root, const char *name, void *data, size_t capacity, size_t *size )
{
    Paths paths;
    if ( !size || !MakePaths(root, name, paths) || (capacity && !data) ) return InvalidArgument;
    *size = 0;
    const int fd = open(paths.finalPath, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if ( fd < 0 ) return errno == ENOENT ? NotFound : IOError;
    uint32_t expected = 0;
    Result result = Inspect(fd, size, &expected);
    if ( result == OK && *size > capacity ) result = BufferTooSmall;
    if ( result == OK ) result = ReadAll(fd, data, *size);
    if ( result == OK && (CRC(0xffffffffu, data, *size) ^ 0xffffffffu) != expected ) result = Corrupt;
    if ( close(fd) != 0 && result == OK ) result = IOError;
    if ( result != OK && result != BufferTooSmall ) *size = 0;
    return result;
}
}
