#pragma once

#include <kernel/utils/ref.h>

#include <alloca.h>
#include <ctype.h>
#include <libc/fs.h>
#include <libc/status.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct irp irp_t;
typedef struct path path_t;
typedef struct binding binding_t;
typedef struct dentry dentry_t;
typedef struct file file_t;
typedef struct file_table file_table_t;

// clang-format off
/**
 * @brief Unique location in the filesystem.
 * @defgroup kernel_fs_path Path
 * @ingroup kernel_fs
 *
 * A path represents a single unique location in the filesystem hierarchy.
 *
 * ## Flags
 *
 * Paths can have flags appended at the end, these flags are parsed to determine the mode of the related operation.
 *
 * Each flag starts with `:` and multiple instances of the same flag are allowed, for example
 * `/path/to/file:append:append:execute`.
 *
 * Included is a list of all available flags:
 *
 * | Flag | Short | Description |
 * |------|-------|-------------|
 * | `read`      | `r` | Open with read permissions. |
 * | `write`     | `w` | Open with write permissions. |
 * | `execute`   | `x` | Open with execute permissions. |
 * | `append`    | `a` | Any data written to the file will be appended to the end. |
 * | `create`    | `c` | Create a regular file, or fail if the file already exists but is not a regular file. |
 * | `directory` | `d` | Create a directory, or fail if the file already exists but is not a directory. |
 * | `symlink`   | `s` | Create a symlink, or fail if the file already exists but is not a symlink. |
 * | `hardlink`  | `h` | Create a hardlink, or fail if the file already exists. |
 * | `exclusive` | `e` | Will cause the open to fail if the file already exists. |
 * | `existing`  | `E` | Force failure if the file does not exist even if any creation flags are specified, useful if you want to, for example, ensure you are opening a directory. |
 * | `truncate`  | `t` | Truncate the file to zero length if it already exists. |
 * | `nofollow`  | `l` | Do not follow symlinks. |
 * | `parents`   | `p` | Create parent directories if they do not exist. |
 * | `locked`    | `L` | Forbid unmounting this binding, useful for hiding directories or files. |
 *
 * For convenience, a single letter short form is also available as shown above, these single letter forms do not need
 * to be separated by colons, for example `/path/to/file:rwfte` is equivalent to
 * `/path/to/file:read:write:file:truncate:exclusive`.
 *
 * The parsed mode is the primary way to handle both the behaviour of vfs operations and permissions in the
 * kernel. For example, a file opened from within a directory which was bound with only read permissions will also have
 * read only permissions, even if the file itself would allow write permissions.
 *
 * If no permissions, i.e. read, write or execute, are specified, the default is to open with the maximum currently
 * allowed permissions.
 *
 * ## Payload
 *
 * In addition to flags, a path can contain an optional payload, specified after a `?` at the end of the path. This is
 * used to pass additional data to the kernel for certain operations. Payloads use the format described in
 * @ref kernel_fs_options.
 *
 * The standard link payloads are:
 *
 * | Flag        | Payload           | Description                                            |
 * | :---------- | :---------------- | :----------------------------------------------------- |
 * | `symlink`   | `target=<path>`   | The target path of the symlink.                        |
 * | `hardlink`  | `target=<fd>`     | The file descriptor of the file to create a hardlink to. |
 *
 * For example, we can create a symlink to `/path/to/target` using the path
 * `/path/to/symlink:symlink?target=/path/to/target`, and a hardlink to the file on descriptor `3` using
 * `/path/to/hardlink:hardlink?target=3`. Because payload values are escaped, a symlink target containing `&` or `=`
 * must escape them as `\&` and `\=`. This can be done automatically by `path_parse_symlink_payload()`.
 *
 * @note The payload itself is not parsed by the path parser, instead it only extracts it and passes it to the vnode
 * being opened as a `NULL`-terminated string, it is then responsible for parsing it and using it as needed. This means
 * that unique filesystems could define additional custom payload options and semantics.
 *
 * ## Forbidden Characters
 *
 * The below characters are forbidden in paths:
 *
 * | Character | Description |
 * | 0 ... 31  | Control characters. |
 * | `<` | Less than. |
 * | `>` | Greater than. |
 * | `:` | Colon (reserved for flags). |
 * | `"` | Double quote. |
 * | `/` | Forward slash. |
 * | `\` | Backslash. |
 * | `|` | Pipe. |
 * | `?` | Question mark (reserved for payload). |
 * | `*` | Asterisk. |
 *
 * These characters are not coincidentally the same characters reserved by Windows NT. As such, using them is already
 * bad practice and their loss is not significant.
 *
 * @see https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file
 *
 * @{
 */
// clang-format on

/**
 * @brief Defer path put.
 *
 * This macro will call `path_put()` on the given path when it goes out of scope.
 *
 * @param path The path to defer.
 */
#define PATH_DEFER(path) __attribute__((cleanup(path_defer_cleanup))) path_t* CONCAT(i, __COUNTER__) = (path)

/**
 * @brief Maximum iterations to handle `..` in a path.
 *
 * This is to prevent infinite loops.
 */
#define PATH_MAX_DOTDOT 1000

/**
 * @brief Maximum iterations to handle symlinks in a path.
 *
 * This is to prevent infinite loops.
 */
#define PATH_MAX_SYMLINK 40

/**
 * @brief Path structure.
 * @struct path_t
 */
typedef struct path
{
    binding_t* binding;
    dentry_t* dentry;
} path_t;

/**
 * @brief Helper to create an empty path.
 *
 * Its important to always use this as some functions, for example `path_copy()`, will deref the existing binding and
 * dentry in the path.
 *
 * @return An empty path.
 */
#define PATH_EMPTY \
    (path_t) \
    { \
        .binding = NULL, .dentry = NULL \
    }

/**
 * @brief Helper to create a path.
 *
 * @param inBinding The binding of the path.
 * @param inDentry The dentry of the path.
 * @return The created path.
 */
#define PATH_CREATE(inBinding, inDentry) \
    (path_t) \
    { \
        .binding = REF(inBinding), .dentry = REF(inDentry), \
    }

/**
 * @brief Check if a path is empty.
 *
 * @param path The path to check.
 * @return true if the path is empty, false otherwise.
 */
#define PATH_IS_EMPTY(path) ((path).binding == NULL && (path).dentry == NULL)

/**
 * @brief Check if a path is valid.
 *
 * @param path The path to check.
 * @return true if the path is valid, false otherwise.
 */
#define PATH_IS_VALID(path) ((path) != NULL && (path)->binding != NULL && (path)->dentry != NULL)

/**
 * @brief Set a path.
 *
 * Will deref the existing binding and dentry in the path if they are not `NULL`.
 *
 * @param path The path to set.
 * @param binding The binding to set.
 * @param dentry The dentry to set.
 */
static inline void path_set(path_t* path, binding_t* binding, dentry_t* dentry)
{
    if (dentry != NULL)
    {
        REF(dentry);
    }

    if (binding != NULL)
    {
        REF(binding);
    }

    if (path->dentry != NULL)
    {
        UNREF(path->dentry);
    }

    if (path->binding != NULL)
    {
        UNREF(path->binding);
    }

    path->dentry = dentry;
    path->binding = binding;
}

/**
 * @brief Copy a path.
 *
 * Will deref the existing binding and dentry in the destination path if they are not `NULL`.
 *
 * @param dest The destination path.
 * @param src The source path.
 */
static inline void path_copy(path_t* dest, const path_t* src)
{
    path_set(dest, src->binding, src->dentry);
}

/**
 * @brief Put a path.
 *
 * Will deref the binding and dentry in the path if they are not `NULL`.
 *
 * @param path The path to put.
 */
static inline void path_put(path_t* path)
{
    if (path->dentry != NULL)
    {
        UNREF(path->dentry);
        path->dentry = NULL;
    }

    if (path->binding != NULL)
    {
        UNREF(path->binding);
        path->binding = NULL;
    }
}

/**
 * @brief Path walking state.
 * @struct path_state_t
 *
 * @note The `dentry` and `binding` members will only hold references while outside of a RCU read-side critical section.
 * For example, during lookups. Within these section there is no need for reference counting, improving performance.
 */
typedef struct path_state
{
    dentry_t* dentry;      ///< The current dentry in the walk.
    binding_t* binding;    ///< The current binding in the walk.
    file_t* root;          ///< The root file, specifies the root path and bindings.
    char* ptr;             ///< Pointer to the current location in the path.
    char* end;             ///< Pointer to the end of the path.
    char* token;           ///< Pointer to the current token in the path.
    size_t tokenLength;    ///< Length of the current component being processed.
    path_mode_t mode;      ///< Parsed mode from the path.
    uint32_t symlinkDepth; ///< Current symlink recursion depth.
    dentry_t* lookup;      ///< A reference to the last "looked up" dentry to keep it and its parents alive.
    status_t (*done)(irp_t* irp, struct path_state* state, file_t* file);
    file_t* file;              ///< Stores the file used in `path_done()`.
    char path[MAX_PATH];       ///< The full path string buffer, not `NULL` terminated.
    char linkBuffer[MAX_PATH]; ///< Temporary buffer for reading symlinks.
    char payload[MAX_PATH];    ///< Temporary buffer for storing the payload of a path.
} path_state_t;

/**
 * @brief Initialize a path state.
 *
 * After or after calling this function the path to walk should be copied to `path_state_t::path`.
 *
 * @param state The path state to initialize.
 */
static inline void path_state_init(path_state_t* state, dentry_t* dentry, binding_t* binding, file_t* root,
    status_t (*done)(irp_t* irp, struct path_state* state, file_t* file))
{
    state->dentry = dentry;
    state->binding = binding;
    state->root = root != NULL ? REF(root) : NULL;
    state->ptr = state->path;
    state->end = NULL;
    state->token = NULL;
    state->tokenLength = 0;
    state->mode = PATH_MODE_NONE;
    state->symlinkDepth = 0;
    state->lookup = NULL;
    state->done = done;
    state->linkBuffer[0] = '\0';
    state->payload[0] = '\0';
    state->file = NULL;
}

/**
 * @brief Asynchronously walk a path.
 *
 * @param irp The IRP to use for the operation.
 * @param state The walking state, must be allocated by the caller but will be freed upon completion.
 * @param length The length of the path string in `state->path`.
 * @return An appropriate status value.
 */
status_t path_walk(irp_t* irp, path_state_t* state, size_t length);

/**
 * @brief Convert a path to a pathname relative to a root path.
 *
 * The resulting pathname will be absolute within the namespace of `root`, and `path` must be reachable from `root`
 * through the dentry and binding hierarchy. Components above `root` are never included.
 *
 * @param path The path to convert.
 * @param root The root path that bounds the pathname, must not be `NULL`.
 * @param pathname The output pathname.
 * @param length The length of the output pathname buffer, must be greater than 0.
 * @return An appropriate status value.
 */
status_t path_to_name(const path_t* path, const path_t* root, char* pathname, size_t length);

/**
 * @brief Convert a mode to a string representation.
 *
 * The resulting string will be null terminated.
 *
 * @param mode The mode to convert.
 * @param out The output string buffer.
 * @param length The length of the output string buffer.
 * @param outLength Output pointer to store the length of the resulting string, excluding the null terminator.
 * @return An appropriate status value.
 */
status_t path_mode_to_string(path_mode_t mode, char* out, uint64_t length, uint64_t* outLength);

/**
 * @brief Check and adjust mode permissions.
 *
 * If no permissions are set in the mode, it will be adjusted to have the maximum allowed permissions.
 *
 * @param mode The mode to check and adjust.
 * @param maxPerms The maximum allowed permissions.
 * @return An appropriate status value.
 */
status_t path_mode_check(path_mode_t* mode, path_mode_t maxPerms);

/**
 * @brief Standard hardlink payload.
 * @struct path_hardlink_payload_t
 */
typedef struct path_hardlink_payload
{
    file_t* target; ///< The file to link to, takes ownership of a reference.
} path_hardlink_payload_t;

/**
 * @brief Standard symlink payload.
 * @struct path_symlink_payload_t
 */
typedef struct path_symlink_payload
{
    char target[MAX_PATH]; ///< The decoded target path.
} path_symlink_payload_t;

/**
 * @brief Parse a standard hardlink payload.
 *
 * The payload must contain a `target=<fd>` option.
 *
 * @param payload The payload string.
 * @param files The file table used to resolve the target descriptor.
 * @param out Output payload structure, the caller must `UNREF()` the target when done.
 * @return An appropriate status value.
 */
status_t path_parse_hardlink_payload(const char* payload, file_table_t* files, path_hardlink_payload_t* out);

/**
 * @brief Parse a standard symlink payload.
 *
 * The payload must contain a non-empty `target=<path>` option.
 *
 * @param payload The payload string.
 * @param out Output payload structure.
 * @return An appropriate status value.
 */
status_t path_parse_symlink_payload(const char* payload, path_symlink_payload_t* out);

static inline void path_defer_cleanup(path_t** path)
{
    if (*path != NULL)
    {
        path_put(*path);
    }
}

/** @} */
