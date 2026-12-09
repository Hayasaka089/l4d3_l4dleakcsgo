// PS4 libkernel metadata boundary. The bundled POSIX stat uses a wider mode_t.
#ifndef FILESYSTEM_PS4_STAT_H
#define FILESYSTEM_PS4_STAT_H
#ifdef _PS4
#include <orbis/libkernel.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
struct PS4NativeStat_t
{
 uint32_t device, inode;
 uint16_t mode, links;
 uint32_t uid, gid, rdevice;
 struct timespec access, modification, change;
 int64_t size, blocks;
 uint32_t blockSize, flags, generation;
 int32_t spare;
 struct timespec birth;
};
static_assert(sizeof(PS4NativeStat_t)==120, "Unexpected PS4 native stat layout");
static_assert(__builtin_offsetof(PS4NativeStat_t,size)==72, "Unexpected PS4 file size offset");
static int PS4_StatPath(const char *path, struct stat *output)
{
 if(!path || !output) { errno=EINVAL; return -1; }
 PS4NativeStat_t native={};
 const int result=sceKernelStat(path,reinterpret_cast<OrbisKernelStat*>(&native));
 if(result<0) { memset(output,0,sizeof(*output)); errno=static_cast<unsigned>(result)&0xffff; return -1; }
 memset(output,0,sizeof(*output));
 output->st_dev=native.device; output->st_ino=native.inode;
 output->st_mode=native.mode; output->st_nlink=native.links;
 output->st_uid=native.uid; output->st_gid=native.gid; output->st_rdev=native.rdevice;
 output->st_atim=native.access; output->st_mtim=native.modification; output->st_ctim=native.change;
 output->st_size=native.size; output->st_blocks=native.blocks;
 output->st_blksize=native.blockSize; output->st_flags=native.flags;
 output->st_gen=native.generation; output->st_birthtim=native.birth;
 return 0;
}
#endif
#endif
