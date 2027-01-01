#include <kernel/fs/options.h>

#include <kernel/fs/file_table.h>
#include <kernel/utils/ref.h>

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define OPTIONS_SCALAR_BUFFER_SIZE 128

static void options_store_bits(uint8_t* destination, size_t size, uint64_t bits)
{
    switch (size)
    {
    case 1:
    {
        uint8_t value = (uint8_t)bits;
        memcpy(destination, &value, sizeof(value));
        break;
    }
    case 2:
    {
        uint16_t value = (uint16_t)bits;
        memcpy(destination, &value, sizeof(value));
        break;
    }
    case 4:
    {
        uint32_t value = (uint32_t)bits;
        memcpy(destination, &value, sizeof(value));
        break;
    }
    case 8:
    {
        uint64_t value = bits;
        memcpy(destination, &value, sizeof(value));
        break;
    }
    default:
        break;
    }
}

static bool options_parse_digits(const char* string, uint64_t max, uint64_t* result)
{
    if (*string == '\0')
    {
        return false;
    }

    uint64_t value = 0;
    for (const char* p = string; *p != '\0'; p++)
    {
        if (*p < '0' || *p > '9')
        {
            return false;
        }
        uint64_t digit = (uint64_t)(*p - '0');
        if (value > (max - digit) / 10)
        {
            return false;
        }
        value = value * 10 + digit;
    }

    *result = value;
    return true;
}

static bool options_parse_uint_value(const char* string, size_t size, uint64_t* bits)
{
    const char* p = string;
    if (*p == '+')
    {
        p++;
    }
    uint64_t max = size == 8 ? 0xFFFFFFFFFFFFFFFFULL : ((1ULL << (size * 8)) - 1);
    return options_parse_digits(p, max, bits);
}

static bool options_parse_int_value(const char* string, size_t size, uint64_t* bits)
{
    const char* p = string;
    bool negative = false;
    if (*p == '+')
    {
        p++;
    }
    else if (*p == '-')
    {
        negative = true;
        p++;
    }

    uint64_t max;
    if (negative)
    {
        max = size == 8 ? (1ULL << 63) : (1ULL << (size * 8 - 1));
    }
    else
    {
        max = size == 8 ? 0x7FFFFFFFFFFFFFFFULL : ((1ULL << (size * 8 - 1)) - 1);
    }

    uint64_t magnitude = 0;
    if (!options_parse_digits(p, max, &magnitude))
    {
        return false;
    }

    *bits = negative ? (uint64_t)(0ULL - magnitude) : magnitude;
    return true;
}

static bool options_parse_fd_value(const char* string, uint64_t* value)
{
    const char* p = string;
    if (*p == '+')
    {
        p++;
    }
    return options_parse_digits(p, 0xFFFFFFFFFFFFFFFFULL, value);
}

static const char* options_scan_until(const char* p, const char* end, char delimiter)
{
    while (p < end)
    {
        if (*p == '\\')
        {
            if (p + 1 >= end)
            {
                return end;
            }
            p += 2;
            continue;
        }
        if (*p == delimiter)
        {
            return p;
        }
        p++;
    }
    return end;
}

static status_t options_decode(const char* start, const char* end, char* out, size_t outSize, size_t* outLength)
{
    if (outSize == 0)
    {
        return ERR(FS, OVERFLOW);
    }

    size_t length = 0;
    for (const char* p = start; p < end; p++)
    {
        unsigned char c;
        if (*p == '\\')
        {
            if (p + 1 >= end)
            {
                return ERR(FS, INVAL);
            }
            p++;
            c = (unsigned char)*p;
        }
        else
        {
            c = (unsigned char)*p;
        }

        if (length + 1 >= outSize)
        {
            return ERR(FS, OVERFLOW);
        }
        out[length++] = (char)c;
    }

    out[length] = '\0';
    if (outLength != NULL)
    {
        *outLength = length;
    }
    return OK;
}

static status_t options_parse_scalar(uint8_t* destination, options_type_t type, size_t size, const char* valueStart,
    const char* valueEnd, bool bare, file_table_t* files)
{
    switch (type)
    {
    case OPTIONS_TYPE_BOOL:
    {
        bool value = true;
        if (!bare)
        {
            char buffer[OPTIONS_SCALAR_BUFFER_SIZE];
            status_t status = options_decode(valueStart, valueEnd, buffer, sizeof(buffer), NULL);
            if (IS_ERR(status))
            {
                return status;
            }
            if (strcmp(buffer, "true") == 0 || strcmp(buffer, "1") == 0)
            {
                value = true;
            }
            else if (strcmp(buffer, "false") == 0 || strcmp(buffer, "0") == 0)
            {
                value = false;
            }
            else
            {
                return ERR(FS, INVAL);
            }
        }
        memcpy(destination, &value, sizeof(value));
        return OK;
    }
    case OPTIONS_TYPE_CSTR:
        return options_decode(valueStart, valueEnd, (char*)destination, size, NULL);
    case OPTIONS_TYPE_UINT:
    {
        char buffer[OPTIONS_SCALAR_BUFFER_SIZE];
        status_t status = options_decode(valueStart, valueEnd, buffer, sizeof(buffer), NULL);
        if (IS_ERR(status))
        {
            return status;
        }
        uint64_t bits = 0;
        if (!options_parse_uint_value(buffer, size, &bits))
        {
            return ERR(FS, INVAL);
        }
        options_store_bits(destination, size, bits);
        return OK;
    }
    case OPTIONS_TYPE_INT:
    {
        char buffer[OPTIONS_SCALAR_BUFFER_SIZE];
        status_t status = options_decode(valueStart, valueEnd, buffer, sizeof(buffer), NULL);
        if (IS_ERR(status))
        {
            return status;
        }
        uint64_t bits = 0;
        if (!options_parse_int_value(buffer, size, &bits))
        {
            return ERR(FS, INVAL);
        }
        options_store_bits(destination, size, bits);
        return OK;
    }
    case OPTIONS_TYPE_FILE:
    {
        char buffer[OPTIONS_SCALAR_BUFFER_SIZE];
        status_t status = options_decode(valueStart, valueEnd, buffer, sizeof(buffer), NULL);
        if (IS_ERR(status))
        {
            return status;
        }
        uint64_t value = 0;
        if (!options_parse_fd_value(buffer, &value))
        {
            return ERR(FS, INVAL);
        }
        if (files == NULL)
        {
            return ERR(FS, INVAL);
        }
        file_t* file = file_table_get(files, (fd_t)value);
        if (file == NULL)
        {
            return ERR(FS, BADFD);
        }
        memcpy(destination, &file, sizeof(file));
        return OK;
    }
    default:
        return ERR(FS, INVAL);
    }
}

static void options_clear_field(uint8_t* out, const options_desc_t* desc)
{
    if (desc->type == OPTIONS_TYPE_FILE)
    {
        file_t* file = NULL;
        memcpy(&file, out + desc->offset, sizeof(file));
        if (file != NULL)
        {
            UNREF(file);
        }
        memset(out + desc->offset, 0, sizeof(file));
        return;
    }

    if (desc->type != OPTIONS_TYPE_ARRAY)
    {
        return;
    }

    if (desc->subtype == OPTIONS_TYPE_FILE)
    {
        size_t count = 0;
        memcpy(&count, out + desc->countOffset, sizeof(count));
        for (size_t i = 0; i < count; i++)
        {
            file_t* file = NULL;
            memcpy(&file, out + desc->offset + i * desc->elementSize, sizeof(file));
            if (file != NULL)
            {
                UNREF(file);
            }
        }
    }

    memset(out + desc->offset, 0, desc->size);
    size_t zero = 0;
    memcpy(out + desc->countOffset, &zero, sizeof(zero));
}

static void options_cleanup(uint8_t* out, const options_desc_t* desc, size_t descAmount)
{
    for (size_t i = 0; i < descAmount; i++)
    {
        options_clear_field(out, &desc[i]);
    }
}

static status_t options_parse_array(uint8_t* out, const options_desc_t* desc, const char* valueStart,
    const char* valueEnd, file_table_t* files)
{
    size_t capacity = desc->size / desc->elementSize;
    size_t count = 0;
    const char* p = valueStart;
    while (p != valueEnd)
    {
        const char* comma = options_scan_until(p, valueEnd, ',');
        if (p == comma)
        {
            return ERR(FS, INVAL);
        }
        if (count >= capacity)
        {
            return ERR(FS, OVERFLOW);
        }

        uint8_t* element = out + desc->offset + count * desc->elementSize;
        status_t status = options_parse_scalar(element, desc->subtype, desc->elementSize, p, comma, false, files);
        if (IS_ERR(status))
        {
            return status;
        }
        count++;
        memcpy(out + desc->countOffset, &count, sizeof(count));

        if (comma == valueEnd)
        {
            break;
        }
        p = comma + 1;
        if (p == valueEnd)
        {
            return ERR(FS, INVAL);
        }
    }
    return OK;
}

static status_t options_parse_field(uint8_t* out, const options_desc_t* desc, const char* valueStart,
    const char* valueEnd, bool hasValue, file_table_t* files)
{
    if (!hasValue && desc->type != OPTIONS_TYPE_BOOL)
    {
        return ERR(FS, INVAL);
    }

    if (desc->type == OPTIONS_TYPE_ARRAY)
    {
        options_clear_field(out, desc);
        return options_parse_array(out, desc, valueStart, valueEnd, files);
    }

    if (desc->type == OPTIONS_TYPE_FILE)
    {
        options_clear_field(out, desc);
    }

    return options_parse_scalar(out + desc->offset, desc->type, desc->size, valueStart, valueEnd, !hasValue, files);
}

static bool options_element_valid(options_type_t type, size_t size)
{
    switch (type)
    {
    case OPTIONS_TYPE_UINT:
    case OPTIONS_TYPE_INT:
        return size == 1 || size == 2 || size == 4 || size == 8;
    case OPTIONS_TYPE_BOOL:
        return size == sizeof(bool);
    case OPTIONS_TYPE_FILE:
        return size == sizeof(file_t*);
    default:
        return false;
    }
}

static bool options_descs_valid(const options_desc_t* desc, size_t descAmount, size_t outSize)
{
    if (descAmount > 0 && desc == NULL)
    {
        return false;
    }

    for (size_t i = 0; i < descAmount; i++)
    {
        const options_desc_t* field = &desc[i];
        if (field->key == NULL || field->key[0] == '\0')
        {
            return false;
        }
        if (field->offset > outSize || field->size > outSize - field->offset || field->size == 0)
        {
            return false;
        }

        switch (field->type)
        {
        case OPTIONS_TYPE_UINT:
        case OPTIONS_TYPE_INT:
            if (field->size != 1 && field->size != 2 && field->size != 4 && field->size != 8)
            {
                return false;
            }
            break;
        case OPTIONS_TYPE_BOOL:
            if (field->size != sizeof(bool))
            {
                return false;
            }
            break;
        case OPTIONS_TYPE_CSTR:
            break;
        case OPTIONS_TYPE_FILE:
            if (field->size != sizeof(file_t*))
            {
                return false;
            }
            break;
        case OPTIONS_TYPE_ARRAY:
            if (!options_element_valid(field->subtype, field->elementSize) || field->elementSize == 0 ||
                field->size % field->elementSize != 0)
            {
                return false;
            }
            if (field->countOffset > outSize || outSize - field->countOffset < sizeof(size_t))
            {
                return false;
            }
            if (field->offset < field->countOffset + sizeof(size_t) && field->countOffset < field->offset + field->size)
            {
                return false;
            }
            break;
        default:
            return false;
        }

        for (size_t j = 0; j < i; j++)
        {
            if (strcmp(desc[j].key, field->key) == 0)
            {
                return false;
            }
        }
    }
    return true;
}

status_t options_parse(const char* payload, const options_desc_t* desc, size_t descAmount, void* out, size_t outSize,
    file_table_t* files)
{
    if (out == NULL || !options_descs_valid(desc, descAmount, outSize))
    {
        return ERR(FS, INVAL);
    }

    memset(out, 0, outSize);
    if (payload == NULL)
    {
        return OK;
    }

    uint8_t* output = (uint8_t*)out;
    const char* payloadEnd = payload + strlen(payload);
    const char* p = payload;
    status_t status = OK;
    while (*p != '\0')
    {
        const char* keyStart = p;
        const char* keyEnd = p;
        while (*keyEnd != '\0' && *keyEnd != '=' && *keyEnd != '&')
        {
            keyEnd++;
        }

        bool hasValue = *keyEnd == '=';
        const char* valueStart = NULL;
        const char* valueEnd = NULL;
        const char* next = keyEnd;
        if (hasValue)
        {
            valueStart = keyEnd + 1;
            valueEnd = options_scan_until(valueStart, payloadEnd, '&');
            next = valueEnd;
        }

        size_t keyLength = (size_t)(keyEnd - keyStart);
        if (keyLength == 0)
        {
            status = ERR(FS, INVAL);
            goto fail;
        }

        const options_desc_t* field = NULL;
        for (size_t i = 0; i < descAmount; i++)
        {
            if (strlen(desc[i].key) == keyLength && memcmp(desc[i].key, keyStart, keyLength) == 0)
            {
                field = &desc[i];
                break;
            }
        }
        if (field == NULL)
        {
            status = ERR(FS, INVAL);
            goto fail;
        }

        status = options_parse_field(output, field, valueStart, valueEnd, hasValue, files);
        if (IS_ERR(status))
        {
            goto fail;
        }

        if (*next == '&')
        {
            p = next + 1;
            if (*p == '\0')
            {
                status = ERR(FS, INVAL);
                goto fail;
            }
        }
        else
        {
            p = next;
        }
    }
    return OK;

fail:
    options_cleanup(output, desc, descAmount);
    return status;
}
