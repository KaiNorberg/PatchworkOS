#pragma once

#include <kernel/fs/binding.h>
#include <kernel/fs/dentry.h>
#include <kernel/fs/devfs.h>
#include <kernel/fs/file.h>
#include <kernel/fs/path.h>
#include <kernel/fs/vnode.h>
#include <kernel/proc/process.h>
#include <kernel/sync/rwlock.h>

#include <libc/fs.h>
#include <libc/list.h>
#include <libc/map.h>
#include <libc/math.h>
#include <libc/proc.h>

/**
 * @brief Virtual File System.
 * @defgroup kernel_fs Virtual File System
 * @ingroup kernel
 *
 * The Virtual File System (VFS) provides a single unified interface for any and all filesystems, including virtual
 * filesystems used to expose kernel resources to user space.
 *
 * @{
 */

/**
 * @brief Generates a new unique ID, to be used for any VFS object.
 *
 * @return A new unique ID.
 */
uint64_t vfs_id_get(void);

/** @} */
