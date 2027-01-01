#ifndef _SYS_9P_H
#define _SYS_9P_H 1

#include <libc/defs.h>

/**
 * @brief 9P Filesystems.
 * @defgroup kernel_fs_9p 9P Filesystem
 * @ingroup kernel_fs
 *
 * This module provides an implementation of the 9P filesystem protocol where the kernel acts as a client to a 9P
 * server, allowing the 9P server to be mounted as a filesystem within the kernel's VFS.
 *
 * The 9p filesystem supports the following options:
 * - `in`: The file descriptor to read 9P messages from.
 * - `out`: The file descriptor to write 9P messages to.
 * - `version`: The 9P protocol version to use, currently only `9P2000` is supported, the default is `9P2000`.

 * @todo Implement the 9P protocol.
 *
 * ## Messages
 *
 * Message types prefixed with 'T' are client-to-server messages, while those prefixed with 'R' are server-to-client
 * messages and are usually in response to a 'T' message. The client is the entity initiating requests, and the server
 * is the entity responding to those requests.
 *
 * All messages follow the format `size[4] type[1] tag[2] ...` where `size` is the total size of the message in bytes
 * (including the size field itself), `type` is one of the message types defined in `ninep_msg_type_t`, and `tag` is a
 * identifier used to match requests and responses.
 *
 * @note The values specified within square brackets indicate the size of each field in bytes and all multi-byte fields
 * are encoded in little-endian format.
 *
 * @see https://9fans.github.io/plan9port/man/man9/intro.html
 *
 * @{
 */

/**
 * @brief 9P message types.
 * @enum ninep_msg_type_t
 */
typedef enum
{
    Tversion = 100,
    Rversion = 101,
    Tauth = 102,
    Rauth = 103,
    Tattach = 104,
    Rattach = 105,
    Terror = 106,
    Rerror = 107,
    Tflush = 108,
    Rflush = 109,
    Twalk = 110,
    Rwalk = 111,
    Topen = 112,
    Ropen = 113,
    Tcreate = 114,
    Rcreate = 115,
    Tread = 116,
    Rread = 117,
    Twrite = 118,
    Rwrite = 119,
    Tclunk = 120,
    Rclunk = 121,
    Tremove = 122,
    Rremove = 123,
    Tstat = 124,
    Rstat = 125,
    Twstat = 126,
    Rwstat = 127,
    Tmax,
} ninep_msg_type_t;

/** @} */

#endif