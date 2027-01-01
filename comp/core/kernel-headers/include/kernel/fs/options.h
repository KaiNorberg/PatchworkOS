#pragma once

#include <libc/defs.h>
#include <libc/status.h>

#include <stddef.h>
#include <stdint.h>

typedef struct file_table file_table_t;

/**
 * @brief Path options parsing.
 * @defgroup kernel_fs_options Options
 * @ingroup kernel_fs
 *
 * The options system provides a standardized way for flags or values to be specified in a paths payload but may also
 * be used by other systems.
 *
 * @see kernel_fs_path
 *
 * ## Format
 *
 * An options string is a sequence of `key=value` pairs separated by `&`. A `key` with no `=` is used to specify flags
 * with its presence denoting `true` and its absence denoting `false`.
 *
 * Keys are matched literally and are not escaped. Values use backslash escaping, for example `\\` and `\&` produce a
 * literal `\` and `&`.
 *
 * Array values are comma-separated, an empty value produces an empty array, and empty elements such as `a,,b` or a
 * trailing comma are invalid.
 *
 * If a key appears more than once, the last occurrence is used.
 *
 * Missing fields are left zeroed.
 *
 * ## Types
 *
 * | Type                | Output field              |
 * | :------------------ | :------------------------ |
 * | `OPTIONS_TYPE_UINT` | Unsigned integer, 1, 2, 4 or 8 bytes. |
 * | `OPTIONS_TYPE_INT`  | Signed integer, 1, 2, 4 or 8 bytes. |
 * | `OPTIONS_TYPE_BOOL` | A `bool`, may be specified as a bare key, or `true`, `false`, `1` or `0`. |
 * | `OPTIONS_TYPE_CSTR` | A `char[size]` buffer, null terminated. |
 * | `OPTIONS_TYPE_FILE` | A `file_t*` resolved from a decimal file descriptor using the provided file table. |
 * | `OPTIONS_TYPE_ARRAY`| A fixed-size array of `size / elementSize` elements of `subtype`, see below. |
 *
 * `OPTIONS_TYPE_FILE` fields take ownership of a reference to the file, the caller must `UNREF()` it when done.
 *
 * `OPTIONS_TYPE_ARRAY` fields store their element count as a `size_t` at `countOffset` in the output structure.
 * `subtype` may be `OPTIONS_TYPE_UINT`, `OPTIONS_TYPE_INT`, `OPTIONS_TYPE_BOOL` or `OPTIONS_TYPE_FILE`. `size` is
 * the total number of bytes in the array and `elementSize` is the number of bytes per element.
 *
 * The output structure is zeroed before parsing, so absent fields read as zero, `NULL` or an empty string.
 *
 * @{
 */

/**
 * @brief Options type enum.
 * @enum options_type_t
 */
typedef enum options_enum
{
    OPTIONS_TYPE_UINT,  ///< Unsigned integer.
    OPTIONS_TYPE_INT,   ///< Signed integer.
    OPTIONS_TYPE_BOOL,  ///< A bool, `true` if the value is present, `false` otherwise.
    OPTIONS_TYPE_CSTR,  ///< A null terminated array of characters.
    OPTIONS_TYPE_FILE,  ///< A `file_t*`, resolved from a file descriptor.
    OPTIONS_TYPE_ARRAY, ///< A fixed-size array of primitives or files.
} options_type_t;

/**
 * @brief Options field structure.
 * @struct options_desc_t
 */
typedef struct options_desc
{
    const char* key;        ///< The option key.
    size_t offset;          ///< Byte offset of the field in the output structure.
    size_t size;            ///< Byte size of the field, for strings the buffer size, for arrays the array size.
    options_type_t type;    ///< The field type.
    options_type_t subtype; ///< Element type, used for arrays.
    size_t elementSize;     ///< Element size in bytes, used for arrays.
    size_t countOffset;     ///< Byte offset of the `size_t` element count in the output structure, used for arrays.
} options_desc_t;

/**
 * @brief Helper macro to define an option descriptor.
 *
 * @param _struct The C structure type.
 * @param _key The option key.
 * @param _member The member name in the C structure.
 * @param _type The `options_type_t` of the field, only the suffix is required, `OPTIONS_TYPE_` is added
 * automatically.
 */
#define OPTIONS_DESC(_struct, _key, _member, _type) \
    (options_desc_t) \
    { \
        .key = (_key), .offset = offsetof(_struct, _member), .size = sizeof(((_struct*)0)->_member), \
        .type = OPTIONS_TYPE_##_type \
    }

/**
 * @brief Helper macro to define an array option descriptor.
 *
 * The count member must be a `size_t`.
 *
 * @param _struct The C structure type.
 * @param _key The option key.
 * @param _member The array member name in the C structure.
 * @param _countMember The member name holding the element count.
 * @param _subtype The `options_type_t` of the elements, only the suffix is required, `OPTIONS_TYPE_` is added
 * automatically.
 */
#define OPTIONS_DESC_ARRAY(_struct, _key, _member, _countMember, _subtype) \
    (options_desc_t) \
    { \
        .key = (_key), .offset = offsetof(_struct, _member), .size = sizeof(((_struct*)0)->_member), \
        .type = OPTIONS_TYPE_ARRAY, .subtype = OPTIONS_TYPE_##_subtype, \
        .elementSize = sizeof(((_struct*)0)->_member[0]), .countOffset = offsetof(_struct, _countMember) \
    }

/**
 * @brief Helper macro to parse an options string using a descriptor array.
 *
 * Derives the descriptor count and output size automatically.
 *
 * @param _payload The options string, may be `NULL` to parse no options.
 * @param _desc A static array of `options_desc_t`.
 * @param _out Output pointer, the structure is zeroed before parsing.
 * @param _files File table used to resolve `OPTIONS_TYPE_FILE` fields, may be `NULL` if no file fields are supplied.
 */
#define OPTIONS_PARSE(_payload, _desc, _out, _files) \
    options_parse((_payload), (_desc), ARRAY_SIZE(_desc), (_out), sizeof(*(_out)), (_files))

/**
 * @brief Parse an options string.
 *
 * @param payload The options string, may be `NULL` to parse no options.
 * @param desc An array of descriptors describing the output structure.
 * @param descAmount The length of the `desc` array.
 * @param out Output pointer, the structure is zeroed before parsing.
 * @param outSize The size of the structure pointed to by the output pointer.
 * @param files File table used to resolve `OPTIONS_TYPE_FILE` fields, may be `NULL` if no file fields are supplied.
 * @return An appropriate status value.
 */
status_t options_parse(const char* payload, const options_desc_t* desc, size_t descAmount, void* out, size_t outSize,
    file_table_t* files);

/** @} */
