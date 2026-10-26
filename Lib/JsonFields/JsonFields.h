#pragma once

#include <Miro/Json.h>

#include <string>
#include <string_view>

namespace jsonfields
{
// Loose reads of Miro values whose shape is not guaranteed: anything missing
// or of another type answers empty instead of throwing.

// The member, or a null value when `value` is not an object or lacks it.
const Miro::JSON& readField(const Miro::JSON& value, std::string_view key);

bool hasField(const Miro::JSON& value, std::string_view key);

std::string readStringField(const Miro::JSON& value, std::string_view key);

// The first element of an array member, when it is a string.
std::string readFirstStringInArray(const Miro::JSON& value, std::string_view key);
} // namespace jsonfields
