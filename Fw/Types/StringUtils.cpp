#include "StringUtils.hpp"
#include <Fw/Types/Assert.hpp>
#include <Fw/Types/ExternalString.hpp>
#include <cstring>
#include <limits>

char* Fw::StringUtils::string_copy(char* destination, const char* source, FwSizeType num) {
    // Handle self-copy and 0 bytes copy
    if (destination == source || num == 0) {
        return destination;
    }
    FW_ASSERT(source != nullptr);
    FW_ASSERT(destination != nullptr);

    // Copying an overlapping range is undefined
    FwSizeType source_len = string_length(source, num) + 1;
    FW_ASSERT(source + source_len <= destination || destination + num <= source);

    char* returned = strncpy(destination, source, static_cast<size_t>(num));
    destination[num - 1] = '\0';
    return returned;
}

const char* Fw::StringUtils::string_last_n(const char* source, const FwSizeType n, const FwSizeType buffer_size) {
    FW_ASSERT(source != nullptr);
    FwSizeType length = Fw::StringUtils::string_length(source, buffer_size);

    // Calculate start index. If string is shorter than N, keep whole string.
    return (length > n) ? source + (length - n) : source;
}

FwSizeType Fw::StringUtils::string_length(const CHAR* source, FwSizeType buffer_size) {
    FwSizeType length = 0;
    FW_ASSERT(source != nullptr);
    for (length = 0; length < buffer_size; length++) {
        if (source[length] == '\0') {
            break;
        }
    }
    return length;
}

bool Fw::StringUtils::string_equals(const CHAR* string_one, const CHAR* string_two, FwSizeType buffer_size) {
    FW_ASSERT(string_one != nullptr);
    FW_ASSERT(string_two != nullptr);
    for (FwSizeType index = 0; index < buffer_size; index++) {
        if (string_one[index] != string_two[index]) {
            return false;
        }
        if (string_one[index] == '\0') {
            break;
        }
    }
    return true;
}

FwSignedSizeType Fw::StringUtils::substring_find(const CHAR* source_string,
                                                 FwSizeType source_size,
                                                 const CHAR* sub_string,
                                                 FwSizeType sub_size) {
    FW_ASSERT(source_string != nullptr);
    FW_ASSERT(sub_string != nullptr);

    // zero size sub-strings should always match, including in an empty source
    if (0 == sub_size) {
        return 0;
    }

    // Cannot find a substring larger than the source
    if (source_size < sub_size) {
        return -1;
    }
    // Confirm that the output type can hold the range of valid results
    FW_ASSERT(source_size - sub_size <= static_cast<FwSizeType>(std::numeric_limits<FwSignedSizeType>::max()));

    // Loop from zero to source_size - sub_size (inclusive)
    for (FwSizeType source_index = 0;
         source_index < (source_size - sub_size + 1) &&
         source_index < static_cast<FwSizeType>(std::numeric_limits<FwSignedSizeType>::max());
         source_index++) {
        // if the current character matches
        for (FwSizeType sub_index = 0; sub_index < sub_size; sub_index++) {
            // Prevent read overrun
            FW_ASSERT((source_index + sub_index) < source_size);
            // if there is a mismatch, go to next character
            if (source_string[source_index + sub_index] != sub_string[sub_index]) {
                break;
            } else if (sub_index == (sub_size - 1)) {
                // if we matched all the way to the end of the substring
                return static_cast<FwSignedSizeType>(source_index);
            }
        }
    }

    // if we make it here, no matches were found
    return -1;
}

FwSignedSizeType Fw::StringUtils::substring_find_last(const CHAR* source_string,
                                                      FwSizeType source_size,
                                                      const CHAR* sub_string,
                                                      FwSizeType sub_size) {
    FW_ASSERT(source_string != nullptr);
    FW_ASSERT(sub_string != nullptr);

    FwSizeType match_index = 0;

    // zero size sub-strings should always match
    if ((source_size > 0) && (0 == sub_size)) {
        match_index = source_size - 1;

        // Ensure we can represent the match_index in a signed num
        FW_ASSERT(static_cast<FwSizeType>(static_cast<FwSignedSizeType>(match_index)) == match_index);

        return static_cast<FwSignedSizeType>(match_index);
    }

    // Cannot find a substring larger than the source
    if (source_size < sub_size) {
        return -1;
    }
    // Confirm that the output type can hold the range of valid results
    FW_ASSERT(source_size - sub_size <= static_cast<FwSizeType>(std::numeric_limits<FwSignedSizeType>::max()));

    // Loop from source_size - sub_size to zero (inclusive)
    const FwSizeType max_start_index = source_size - sub_size;
    for (FwSizeType ii = 0; ii <= max_start_index; ii++) {
        const FwSizeType source_index = max_start_index - ii;

        // if the current character matches
        for (FwSizeType sub_index = 0; sub_index < sub_size; sub_index++) {
            // Prevent read overrun
            FW_ASSERT((source_index + sub_index) < source_size);
            // if there is a mismatch, go to next character
            if (source_string[source_index + sub_index] != sub_string[sub_index]) {
                break;
            } else if (sub_index == (sub_size - 1)) {
                // if we matched all the way to the end of the substring
                match_index = source_index;

                // Ensure the result converts properly
                FW_ASSERT(static_cast<FwSizeType>(static_cast<FwSignedSizeType>(match_index)) == match_index);

                return static_cast<FwSignedSizeType>(match_index);
            }
        }
    }

    // if we make it here, no matches were found
    return -1;
}
