// ===============================================================================
// |                                                                             |
// |  COPYRIGHT NovAtel Inc, 2022. All rights reserved.                          |
// |                                                                             |
// |  Permission is hereby granted, free of charge, to any person obtaining a    |
// |  copy of this software and associated documentation files (the "Software"), |
// |  to deal in the Software without restriction, including without limitation  |
// |  the rights to use, copy, modify, merge, publish, distribute, sublicense,   |
// |  and/or sell copies of the Software, and to permit persons to whom the      |
// |  Software is furnished to do so, subject to the following conditions:       |
// |                                                                             |
// |  The above copyright notice and this permission notice shall be included    |
// |  in all copies or substantial portions of the Software.                     |
// |                                                                             |
// |  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR |
// |  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,   |
// |  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL    |
// |  THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER |
// |  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING    |
// |  FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER        |
// |  DEALINGS IN THE SOFTWARE.                                                  |
// |                                                                             |
// ===============================================================================
// ! \file composite_field.cpp
// ===============================================================================

#include "novatel_edie/decoders/common/composite_field.hpp"

using namespace novatel::edie;

// FieldArray implementations

FieldArray::FieldArray(std::vector<std::byte> bytes_, FieldInfo::ConstPtr fieldInfo_)
    : storage(detail::FixedFieldRegion(std::move(bytes_))), fieldInfo(std::move(fieldInfo_))
{
    if (fieldInfo == nullptr || fieldInfo->varFieldCount > 0 || fieldInfo->fixedFieldBytes == 0)
    {
        throw std::runtime_error("FieldArray(): fixed storage requires field info with nonzero fixed field bytes and no variable fields");
    }
    if (std::get<detail::FixedFieldRegion>(storage).size() % fieldInfo->fixedFieldBytes != 0)
    {
        throw std::runtime_error("FieldArray(): data size must be a multiple of fixed field bytes");
    }
}

// CompositeField implementations

CompositeField::CompositeField(FieldInfo::ConstPtr fieldInfo_) : fieldInfo(std::move(fieldInfo_))
{
    if (!fieldInfo) { return; }

    fixedFields.resize(fieldInfo->fixedFieldBytes); // Zero-initializes every fixed field
    varFields.resize(fieldInfo->varFieldCount);
    for (const auto& fieldDef : fieldInfo->messageOrderedFields)
    {
        switch (fieldDef->type)
        {
        case FIELD_TYPE::FIELD_ARRAY:
            varFields[fieldDef->index] = FieldArray(std::vector<CompositeField>{}, dynamic_cast<const FieldArrayField&>(*fieldDef).fieldInfo);
            break;
        case FIELD_TYPE::VARIABLE_LENGTH_ARRAY:
            SimpleTypeVisitor(*fieldDef, [&](auto&& arg) {
                using ValueT = std::conditional_t<std::is_same_v<std::decay_t<decltype(arg)>, bool>, uint8_t, std::decay_t<decltype(arg)>>;
                varFields[fieldDef->index] = std::vector<ValueT>{};
            });
            break;
        case FIELD_TYPE::RESPONSE_STR: [[fallthrough]];
        case FIELD_TYPE::STRING: varFields[fieldDef->index] = std::string{}; break;
        default: break;
        }
    }
}

void CompositeField::SetFieldInfo(FieldInfo::ConstPtr fieldInfo_)
{
    fieldInfo = std::move(fieldInfo_);
    if (fieldInfo) { resize(fieldInfo->fixedFieldBytes, fieldInfo->varFieldCount); }
}

void CompositeField::SetFieldInfo(const MessageDefinition::ConstPtr& definition_, const std::optional<uint32_t>& defCrc_)
{
    if (definition_ == nullptr)
    {
        fieldInfo.reset();
        return;
    }

    if (defCrc_.has_value())
    {
        const auto it = definition_->fieldInfo.find(defCrc_.value());
        if (it != definition_->fieldInfo.end())
        {
            SetFieldInfo(it->second);
            return;
        }
    }

    const auto it = definition_->fieldInfo.find(definition_->latestMessageCrc);
    SetFieldInfo(it != definition_->fieldInfo.end() ? it->second : nullptr);
}

size_t CompositeField::GetFieldSize(const BaseField& field_) const
{
    switch (field_.type)
    {
    case FIELD_TYPE::FIXED_LENGTH_ARRAY: return detail::FixedElementCount(field_);
    case FIELD_TYPE::VARIABLE_LENGTH_ARRAY: [[fallthrough]];
    case FIELD_TYPE::FIELD_ARRAY: [[fallthrough]];
    case FIELD_TYPE::STRING: [[fallthrough]];
    case FIELD_TYPE::RESPONSE_STR:
        if (field_.index >= varFields.size()) { throw std::runtime_error("GetFieldSize(): var field index out of range"); }

        return std::visit(
            [](const auto& value) -> size_t {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, std::string> || std::is_same_v<T, FieldArray> || is_specialization_of_v<T, std::vector>)
                {
                    return value.size();
                }
                else { throw std::runtime_error("GetFieldSize(): scalar values are not valid var field payloads"); }
            },
            varFields[field_.index]);
    default: return 1;
    }
}

size_t CompositeField::GetFieldByteSize(const BaseField& field_) const
{
    switch (field_.type)
    {
    case FIELD_TYPE::FIXED_LENGTH_ARRAY: return detail::FixedElementCount(field_) * field_.dataType.length;
    case FIELD_TYPE::VARIABLE_LENGTH_ARRAY: [[fallthrough]];
    case FIELD_TYPE::FIELD_ARRAY: [[fallthrough]];
    case FIELD_TYPE::STRING: [[fallthrough]];
    case FIELD_TYPE::RESPONSE_STR:
        if (field_.index >= varFields.size()) { throw std::runtime_error("GetFieldByteSize(): var field index out of range"); }

        return std::visit(
            [&field_](const auto& value) -> size_t {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, std::string> || std::is_same_v<T, std::vector<std::byte>>) { return value.size(); }
                else if constexpr (std::is_same_v<T, FieldArray>)
                {
                    const auto* fieldArrayField = dynamic_cast<const FieldArrayField*>(&field_);
                    if (fieldArrayField == nullptr) { throw std::runtime_error("GetFieldByteSize(): missing field array metadata"); }
                    if (fieldArrayField->fieldInfo->varFieldCount == 0) { return fieldArrayField->fieldInfo->fixedFieldBytes * value.size(); }
                    size_t byteSize = 0;
                    for (const auto& record : value)
                    {
                        record.WithFields([&](const CompositeField& fields) {
                            for (const auto& field : fieldArrayField->fieldInfo->messageOrderedFields)
                            {
                                byteSize += fields.GetFieldByteSize(*field);
                            }
                        });
                    }
                    return byteSize;
                }
                else if constexpr (std::is_arithmetic_v<T>)
                {
                    throw std::runtime_error("GetFieldByteSize(): scalar values are not valid var field payloads");
                }
                else if constexpr (is_specialization_of_v<T, std::vector>) { return sizeof(typename T::value_type) * value.size(); }
                else { throw std::runtime_error("GetFieldByteSize(): unsupported var field payload type"); }
            },
            varFields[field_.index]);
    default: return field_.dataType.length;
    }
}

FieldValueVariant CompositeField::GetFieldValueVariant(const BaseField& field_) const
{
    switch (field_.type)
    {
    case FIELD_TYPE::VARIABLE_LENGTH_ARRAY: [[fallthrough]];
    case FIELD_TYPE::STRING: [[fallthrough]];
    case FIELD_TYPE::FIELD_ARRAY: [[fallthrough]];
    case FIELD_TYPE::RESPONSE_STR: return varFields.at(field_.index);
    default:
        const bool isArray = field_.type == FIELD_TYPE::FIXED_LENGTH_ARRAY;
        const auto* fieldPtr = fixedFields.data() + field_.index;
        const size_t count = detail::FixedElementCount(field_);
        FieldValueVariant result;
        SimpleTypeVisitor(field_, [&](auto tag_) {
            using T = decltype(tag_);
            if (isArray) { result = TypedBuffer<T>{fieldPtr, count}; }
            else { result = LoadValueFromBuffer<T>(fieldPtr); }
        });
        return result;
    }
}
