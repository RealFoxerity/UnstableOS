#ifndef VFS_H
#define VFS_H
#include <stddef.h>
#include "fs.h"
#include <sys/stat.h>

#define VFS_LOOKUP_ESCAPE 1

#define PATH_PARENT ".."
#define PATH_CURRENT "."

/*
posix says // is implementation defined so the idea is to have special functionality there
nothing is yet implemented but i am thinking of having devices and network sockets there
so
//disk1
//net/tcp/1.2.3.4/1111
...
*/
#define PATH_METADIR "//"

#include <dirent.h>
#include <time.h>
struct vfs_ops {
    // implementations need to do their own PAUSE_SIGNALS and RESTORE_SIGNALS
    // implementations need to set the new file->size on change
    // implementations need to set the new btime on creat()
    // mtime and atime are handled by the vfs layer
    // all of these functions do >=0 success, <0 error (negative errno)

    int (*fs_init)   (superblock_t * sb); // called on mount
    int (*fs_deinit) (superblock_t * sb); // called on umount TODO: error handling in umount

    // called on sync and halt
    // sync all filesystem related information to disk (not necessarily file data)
    // basically do whatever fs_deinit would while leaving the fs in a usable state
    int (*sync)(superblock_t * sb);

    // gets/creates the inode of a specified file
    // returns standard errnos or VFS_LOOKUP_ESCAPE on root/..
    // if last == NULL, last is assumed to be mounted /
    // implementations need to fill the inode_t struct with enough info for a full stat()
    // flags primarily meant to pass to register inode to use for dev initialization
    // when opening symlinks, return the target path size in the size field
    int (*lookup)   (superblock_t * sb, inode_t * last, const char * pathname, inode_t ** inode_out, unsigned short flags);

    // called on closing of the very last instance of an inode, on sync, and on halt
    // should sync (if supported) timestamps, mode, and uid/gid, and any other related private file data
    // this function should leave the inode in a usable state if instances >0
    int (*release)   (inode_t * inode);

    // pread also acts as readlink, in case fd is a symbolic link, reads back the symlink target path
    // in the readlink case, it isn't a requirement to support offset other than 0, the kernel will always call it with 0
    ssize_t (*pread) (file_descriptor_t * fd, void * buf, size_t n, off_t offset);
    ssize_t (*pwrite)(file_descriptor_t * fd, const void * buf, size_t n, off_t offset);

    // if the fs requires special handling outside of just generic seeking, will default to generic_seek if NULL
    off_t   (*seek)  (file_descriptor_t * fd, off_t off, int whence);


    // doubles as rmdir if file is a directory
    // implementations are required to do all locking needed to not race on unlink and open/lookup
    // MT safety is guaranteed by sys_unlinkat, don't need to lock the inode separately
    int (*unlink)    (inode_t * parent, const char * name);
    int (*trunc)     (inode_t * file, off_t length);

    // all creating functions are required to check whether the file already exists or not
    // keep mode clear of format type
    int (*creat)     (inode_t * parent, const char * pathname, mode_t mode, inode_t ** inode_out);
    int (*mkdir)     (inode_t * parent, const char * pathname, mode_t mode, inode_t ** inode_out);
    // only for the device mknod, put S_IFBLK or S_IFCHR into mode
    int (*mknod)     (inode_t * parent, const char * pathname, mode_t mode, dev_t dev);
    int (*mkfifo)    (inode_t * parent, const char * pathname, mode_t mode);

    int (*link)      (inode_t * file, inode_t * parent, const char * pathname);
    // note: mode is for now only ever 0777 as per usual
    // we do support "secure symlinks" (currently only for read for readlink and execute for traversal)
    // but POSIX doesn't define any function that would set the permissions while creating
    int (*symlink)   (inode_t * parent, const char * pathname, const char * target, mode_t mode);

    // implementations should double-check that no race leading to name existing happened
    int (*rename)    (inode_t * old, const char * oldname, inode_t * new, const char * newname);

    // note: fd offset 0 is considered the "." folder to simplify userspace rewinddir()
    // the function implementation is required to set fd->off to new offset
    // do not just read fd->off, use offset, fd->off is prone to races
    // always check valid offsets, seekdir isn't passed to vfs seek
    ssize_t (*readdir) (file_descriptor_t * fd, struct dirent * dent, size_t dent_size, off_t offset);
    //off_t(*telldir)(file_descriptor_t * fd); // handled via normal seek()
    //off_t(*seekdir)(file_descriptor_t * fd);
    //void(*rewinddir)(file_descriptor_t * fd);

    // the following are just 0/1 if supported, the vfs layer sets stuff in the inode_t struct, see release()
    // read-only filesystems don't need to set any of these
    char utimes_supported;
    char chmod_supported;
    char chown_supported;
    char chgrp_supported;
    char block_count_supported;

    // for utimesat, stat will return these anyway
    char btime_supported; // only ext2 and tmpfs
    char ctime_supported;
    char mtime_supported;
    char atime_supported;

    // if unlink can be performed on opened files
    // e.g. ext2 can and fat cannot
    char unlink_opened_supported;

    // constants for chown/chgrp
    uid_t uid_max;
    gid_t gid_max;

    time_t max_btime, max_ctime, max_mtime, max_atime;
    time_t min_btime, min_ctime, min_mtime, min_atime;
};

#define SUPPORTED_FS_COUNT 6
#define FSTYPES \
    X(tarfs) \
    X(tmpfs) \
    X(devfs) \
    X(procfs) \
    X(fat) \
    X(ext2)

#define X(a) FS_ ## a,
enum supported_filesystems {
    FSTYPES
};
#undef X
extern const char * fs_names[SUPPORTED_FS_COUNT];
extern const struct vfs_ops * fs_operations[SUPPORTED_FS_COUNT]; // defined in vfs.c, assigned in files belonging to individual fs

extern rw_spinlock_t mount_lock;
extern superblock_t * root_superblock;
extern superblock_t * mounts;
#endif