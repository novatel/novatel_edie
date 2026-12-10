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
// ! \file message_database.hpp
// ===============================================================================

#ifndef MESSAGE_DATABASE_HPP
#define MESSAGE_DATABASE_HPP

#include <algorithm>
#include <cassert>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>

#include "novatel_edie/common/common.hpp"
#include "novatel_edie/common/crc.hpp"
#include "novatel_edie/common/logger.hpp"

namespace novatel::edie {

//-----------------------------------------------------------------------
//! \enum DATA_TYPE
//! \brief Data type name string represented as an enum.
//-----------------------------------------------------------------------
enum class DATA_TYPE
{
    BOOL,
    CHAR,
    UCHAR,
    SHORT,
    USHORT,
    INT,
    UINT,
    LONG,
    ULONG,
    LONGLONG,
    ULONGLONG,
    FLOAT,
    DOUBLE,
    HEXBYTE,
    SATELLITEID,
    UNKNOWN
};

//!< returns the size associated with a datatype
constexpr size_t DataTypeSize(const DATA_TYPE eType_)
{
    switch (eType_)
    {
    case DATA_TYPE::BOOL: return sizeof(int32_t);
    case DATA_TYPE::HEXBYTE: return sizeof(uint8_t);
    case DATA_TYPE::CHAR: return sizeof(int8_t);
    case DATA_TYPE::UCHAR: return sizeof(uint8_t);
    case DATA_TYPE::SHORT: return sizeof(int16_t);
    case DATA_TYPE::USHORT: return sizeof(uint16_t);
    case DATA_TYPE::INT: return sizeof(int32_t);
    case DATA_TYPE::UINT: return sizeof(uint32_t);
    case DATA_TYPE::LONG: return sizeof(int32_t);
    case DATA_TYPE::ULONG: return sizeof(uint32_t);
    case DATA_TYPE::LONGLONG: return sizeof(int64_t);
    case DATA_TYPE::ULONGLONG: return sizeof(uint64_t);
    case DATA_TYPE::FLOAT: return sizeof(float);
    case DATA_TYPE::DOUBLE: return sizeof(double);
    case DATA_TYPE::SATELLITEID: return sizeof(uint32_t);
    default: return 0;
    }
}

constexpr std::string_view DataTypeToString(const DATA_TYPE eDataType_)
{
    switch (eDataType_)
    {
    case DATA_TYPE::BOOL: return "BOOL";
    case DATA_TYPE::CHAR: return "CHAR";
    case DATA_TYPE::UCHAR: return "UCHAR";
    case DATA_TYPE::SHORT: return "SHORT";
    case DATA_TYPE::USHORT: return "USHORT";
    case DATA_TYPE::INT: return "INT";
    case DATA_TYPE::UINT: return "UINT";
    case DATA_TYPE::LONG: return "LONG";
    case DATA_TYPE::ULONG: return "ULONG";
    case DATA_TYPE::LONGLONG: return "LONGLONG";
    case DATA_TYPE::ULONGLONG: return "ULONGLONG";
    case DATA_TYPE::FLOAT: return "FLOAT";
    case DATA_TYPE::DOUBLE: return "DOUBLE";
    case DATA_TYPE::HEXBYTE: return "HEXBYTE";
    case DATA_TYPE::SATELLITEID: return "SATELLITEID";
    case DATA_TYPE::UNKNOWN: return "UNKNOWN";
    default: return "UNKNOWN";
    }
}

// TODO: this table is misleading, as one DATA_TYPE may correspond to many different conversion strings
//!< returns conversion string associated with a datatype
inline std::string DataTypeConversion(const DATA_TYPE eType_)
{
    switch (eType_)
    {
    case DATA_TYPE::BOOL: return "%d";
    case DATA_TYPE::CHAR: return "%c";
    case DATA_TYPE::UCHAR: return "%uc";
    case DATA_TYPE::SHORT: return "%hd";
    case DATA_TYPE::USHORT: return "%hu";
    case DATA_TYPE::INT: return "%d";
    case DATA_TYPE::UINT: return "%u";
    case DATA_TYPE::LONG: return "%ld";
    case DATA_TYPE::ULONG: return "%lu";
    case DATA_TYPE::LONGLONG: return "%lld";
    case DATA_TYPE::ULONGLONG: return "%llu";
    case DATA_TYPE::FLOAT: return "%f";
    case DATA_TYPE::DOUBLE: return "%lf";
    case DATA_TYPE::HEXBYTE: return "%Z"; // these are not valid default conversion strings
    case DATA_TYPE::SATELLITEID: return "%id";
    default: return "%";
    }
}

//!< Mapping from String to data type enums.
static const std::unordered_map<std::string, DATA_TYPE> DataTypeEnumLookup = {
    {"BOOL", DATA_TYPE::BOOL},      {"HEXBYTE", DATA_TYPE::HEXBYTE},   {"CHAR", DATA_TYPE::CHAR},
    {"UCHAR", DATA_TYPE::UCHAR},    {"SHORT", DATA_TYPE::SHORT},       {"USHORT", DATA_TYPE::USHORT},
    {"INT", DATA_TYPE::INT},        {"UINT", DATA_TYPE::UINT},         {"LONG", DATA_TYPE::LONG},
    {"ULONG", DATA_TYPE::ULONG},    {"LONGLONG", DATA_TYPE::LONGLONG}, {"ULONGLONG", DATA_TYPE::ULONGLONG},
    {"FLOAT", DATA_TYPE::FLOAT},    {"DOUBLE", DATA_TYPE::DOUBLE},     {"SATELLITEID", DATA_TYPE::SATELLITEID},
    {"UNKNOWN", DATA_TYPE::UNKNOWN}};

//-----------------------------------------------------------------------
//! \enum FIELD_TYPE
//! \brief Field type string represented as an enum.
//-----------------------------------------------------------------------
enum class FIELD_TYPE
{
    SIMPLE,                //!< Simple type.
    ENUM,                  //!< Enum type.
    FIXED_LENGTH_ARRAY,    //!< Fixed-sized array.
    VARIABLE_LENGTH_ARRAY, //!< Variable-length array.
    STRING,                //!< String type.
    FIELD_ARRAY,           //!< Array of other fields.
    RESPONSE_ID,           //!< Fabricated response ID field.
    RESPONSE_STR,          //!< Fabricated response string field.
    RXCONFIG_HEADER,       //!< Fabricated RXCONFIG header field.
    RXCONFIG_BODY,         //!< Fabricated RXCONFIG body field.
    UNKNOWN                //!< Unknown.
};

//!< Mapping from String to field type enums.
static const std::unordered_map<std::string, FIELD_TYPE> FieldTypeEnumLookup = {{"SIMPLE", FIELD_TYPE::SIMPLE},
                                                                                {"ENUM", FIELD_TYPE::ENUM},
                                                                                {"FIXED_LENGTH_ARRAY", FIELD_TYPE::FIXED_LENGTH_ARRAY},
                                                                                {"VARIABLE_LENGTH_ARRAY", FIELD_TYPE::VARIABLE_LENGTH_ARRAY},
                                                                                {"STRING", FIELD_TYPE::STRING},
                                                                                {"FIELD_ARRAY", FIELD_TYPE::FIELD_ARRAY},
                                                                                {"UNKNOWN", FIELD_TYPE::UNKNOWN}};

constexpr std::string_view FieldTypeToString(const FIELD_TYPE eFieldType_)
{
    switch (eFieldType_)
    {
    case FIELD_TYPE::SIMPLE: return "SIMPLE";
    case FIELD_TYPE::ENUM: return "ENUM";
    case FIELD_TYPE::FIXED_LENGTH_ARRAY: return "FIXED_LENGTH_ARRAY";
    case FIELD_TYPE::VARIABLE_LENGTH_ARRAY: return "VARIABLE_LENGTH_ARRAY";
    case FIELD_TYPE::STRING: return "STRING";
    case FIELD_TYPE::FIELD_ARRAY: return "FIELD_ARRAY";
    case FIELD_TYPE::RESPONSE_ID: return "RESPONSE_ID";
    case FIELD_TYPE::RESPONSE_STR: return "RESPONSE_STR";
    case FIELD_TYPE::RXCONFIG_HEADER: return "RXCONFIG_HEADER";
    case FIELD_TYPE::RXCONFIG_BODY: return "RXCONFIG_BODY";
    case FIELD_TYPE::UNKNOWN: return "UNKNOWN";
    default: return "UNKNOWN";
    }
}

//-----------------------------------------------------------------------
//! \struct EnumDataType
//! \brief Enum Data Type representing contents of UI DB.
//-----------------------------------------------------------------------
struct EnumDataType
{
    uint32_t value{0};
    std::string name;
    std::string description;

    [[nodiscard]] bool operator==(const EnumDataType& other) const
    {
        return value == other.value && name == other.name && description == other.description;
    }
    [[nodiscard]] bool operator!=(const EnumDataType& other) const { return !(*this == other); }
};

//-----------------------------------------------------------------------
//! \struct EnumDefinition
//! \brief Enum Definition representing contents of UI DB.
//-----------------------------------------------------------------------
struct EnumDefinition
{
    std::string _id;
    std::string name;
    std::vector<EnumDataType> enumerators;
    std::unordered_map<std::string_view, uint32_t> nameValue;        // cached
    std::unordered_map<std::string_view, uint32_t> descriptionValue; // cached
    std::unordered_map<uint32_t, std::string_view> valueName;        // cached
    uint32_t unknownValue{0};                                        // cached; one greater than the largest enumerator value

    using Ptr = std::shared_ptr<EnumDefinition>;
    using ConstPtr = std::shared_ptr<const EnumDefinition>;

    EnumDefinition() = default;
    ~EnumDefinition() = default;

    EnumDefinition(std::string id_, std::string name_, std::vector<EnumDataType> enumerators_)
        : _id(std::move(id_)), name(std::move(name_)), enumerators(std::move(enumerators_))
    {
        RebuildCaches();
    }

    //----------------------------------------------------------------------------
    //! \brief Deep copy. The lookup maps are rebuilt against the new
    //! `enumerators` vector — a default copy would alias the source's
    //! enumerator strings via the `string_view` keys, dangling once the source
    //! is destroyed.
    //----------------------------------------------------------------------------
    EnumDefinition(const EnumDefinition& other) : _id(other._id), name(other.name), enumerators(other.enumerators) { RebuildCaches(); }

    EnumDefinition& operator=(const EnumDefinition& other)
    {
        if (this == &other) { return *this; }
        _id = other._id;
        name = other.name;
        enumerators = other.enumerators;
        RebuildCaches();
        return *this;
    }

    EnumDefinition(EnumDefinition&&) = default;
    EnumDefinition& operator=(EnumDefinition&&) = default;

    void RebuildCaches()
    {
        nameValue.clear();
        valueName.clear();
        descriptionValue.clear();
        uint32_t maxVal = 0;
        for (const auto& enumerator : enumerators)
        {
            maxVal = std::max(maxVal, enumerator.value);
            nameValue[enumerator.name] = enumerator.value;
            valueName[enumerator.value] = enumerator.name;
            descriptionValue[enumerator.description] = enumerator.value;
        }
        unknownValue = maxVal + 1;
        assert(unknownValue > maxVal &&
               "Overflow encountered when determining placeholder value. Enumerator values are expected to be within [0, 2^31).");
    }
};

//-----------------------------------------------------------------------
//! \struct SimpleDataType
//! \brief Struct containing elements of simple data type fields in the
//! UI DB.
//-----------------------------------------------------------------------
struct SimpleDataType
{
    DATA_TYPE name{DATA_TYPE::UNKNOWN};
    uint16_t length{0};
    std::string description;

    [[nodiscard]] bool operator==(const SimpleDataType& other) const
    {
        return name == other.name && length == other.length && description == other.description;
    }
    [[nodiscard]] bool operator!=(const SimpleDataType& other) const { return !(*this == other); }
};

//-----------------------------------------------------------------------
//! \struct BitMaskMapEntry
//! \brief Struct containing a BitMask and the ID of the EnumDefinition for data extracted with it (if any).
//-----------------------------------------------------------------------
struct BitMaskMapEntry
{
    std::string enumId;                        // id of the associated enum definition; "" if no enum meaning
    EnumDefinition::ConstPtr enumDef{nullptr}; // cached; resolved from enumId, null if none
    BitMask bitfield;

    //! Compares the non-cached fields, so `enumDef` is excluded.
    [[nodiscard]] bool operator==(const BitMaskMapEntry& other) const { return bitfield == other.bitfield && enumId == other.enumId; }
    [[nodiscard]] bool operator!=(const BitMaskMapEntry& other) const { return !(*this == other); }
};

//-----------------------------------------------------------------------
//! \struct BitMaskMap
//! \brief A named collection of bitmask sub-fields, keyed by sub-field name.
//-----------------------------------------------------------------------
struct BitMaskMap
{
    std::string _id;
    std::string name;
    std::unordered_map<std::string, BitMaskMapEntry> masks;

    [[nodiscard]] bool operator==(const BitMaskMap& other) const { return _id == other._id && name == other.name && masks == other.masks; }
    [[nodiscard]] bool operator!=(const BitMaskMap& other) const { return !(*this == other); }

    using Ptr = std::shared_ptr<BitMaskMap>;
    using ConstPtr = std::shared_ptr<const BitMaskMap>;
};

//-----------------------------------------------------------------------
//! \brief A value of one of the types a simple or enum field decodes to.
//-----------------------------------------------------------------------
using SimpleValueVariant = std::variant<bool, int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t, float, double>;

//-----------------------------------------------------------------------
//! \struct BaseField
//! \brief Struct containing elements of basic fields in the UI DB.
//-----------------------------------------------------------------------
struct BaseField
{
    std::string name;
    FIELD_TYPE type{FIELD_TYPE::UNKNOWN};
    std::string description;
    std::string conversion;
    std::string bitMaskId;            // id of the associated bitmask definition; "" if none
    BitMaskMap::ConstPtr bitMasks;    // cached; resolved from bitMaskId, null if none
    uint32_t conversionHash{0ULL};    // cached
    std::optional<int32_t> width;     // cached
    std::optional<int32_t> precision; // cached
    bool isString{false};             // cached; has a FIELD_TYPE of STRING or conversion string of either %s or %S
    bool isCsv{false};                // cached; Ascii encoding of this field is comma-separated,
                                      // true for arrays which are not strings and do not use the %Z or %P conversion strings
    SimpleDataType dataType;
    size_t index{0};                                // if fixed, this is the byte offset of the field in CompositeField.fixedFields
                                                    // if variable, this is the index of the field in CompositeField.variableFields
    std::optional<SimpleValueVariant> defaultValue; // the value used when a command leaves this field out, of the type
                                                    // the field decodes to; for arrays, the value of each element

    BaseField() = default;

    BaseField(std::string name_, FIELD_TYPE type_, std::string conversion_, DATA_TYPE eDataTypeName_) : name(std::move(name_)), type(type_)
    {
        dataType.name = eDataTypeName_;
        dataType.length = static_cast<uint16_t>(DataTypeSize(eDataTypeName_));
        if (!conversion_.empty()) { SetConversion(std::move(conversion_)); }
    }

    virtual ~BaseField() = default;

    //----------------------------------------------------------------------------
    //! \brief Compares the non-cached fields. Returns true when `other` has the
    //! same runtime type and every non-cached field compares equal.
    //
    //! Cached fields are intentionally excluded from the comparison. For
    //! example, `EnumField::enumDef` is a cache derived from `enumId`, and we
    //! want two `EnumField` instances that name the same enum to compare equal
    //! regardless of which database happens to have resolved their cache
    //! pointer.
    //----------------------------------------------------------------------------
    [[nodiscard]] bool operator==(const BaseField& other) const { return typeid(*this) == typeid(other) && equalsImpl(other); }

    [[nodiscard]] bool operator!=(const BaseField& other) const { return !(*this == other); }

    //----------------------------------------------------------------------------
    //! \brief Produce a deep copy of this field definition.
    //
    //! Subclasses must override to preserve their runtime type. The base
    //! implementation copy-constructs a plain `BaseField` and is correct only
    //! for `FIELD_TYPE`s that don't have a subclass (`SIMPLE`, `STRING`,
    //! `RESPONSE_ID`, `RESPONSE_STR`, `RXCONFIG_*`, `UNKNOWN`).
    //
    //! `FieldArrayField::clone()` recursively deep-copies its nested `fields`
    //! vector so the resulting tree shares no `shared_ptr<BaseField>` storage
    //! with the source.
    //
    //! `EnumField::enumDef` and other `*Definition::ConstPtr` members are
    //! shallow-copied: those entities are treated as immutable values, so
    //! sharing the pointer is safe.
    //----------------------------------------------------------------------------
    [[nodiscard]] virtual std::shared_ptr<BaseField> clone() const { return std::make_shared<BaseField>(*this); }

    void SetConversion(std::string&& sConversion_)
    {
        const char* sConvertString = sConversion_.c_str();

        if (*sConvertString != '%') { throw std::runtime_error("Encountered an unexpected character in conversion string"); }
        ++sConvertString;

        std::optional<int32_t> newWidth;
        if (std::isdigit(*sConvertString))
        {
            newWidth = std::stoi(sConvertString);
            sConvertString += std::to_string(*newWidth).length();
        }

        if (*sConvertString == '.') { ++sConvertString; }

        std::optional<int32_t> newPrecision;
        if (std::isdigit(*sConvertString))
        {
            newPrecision = std::stoi(sConvertString);
            sConvertString += std::to_string(*newPrecision).length();
        }

        if (!std::isalpha(*sConvertString)) { throw std::runtime_error("Conversion string must contain a character"); }

        uint32_t newHash = 0;
        while (std::isalpha(*sConvertString)) { CalculateCharacterCrc32(newHash, *sConvertString++); }

        if (*sConvertString != '\0') { throw std::runtime_error("Encountered an unexpected character in conversion string"); }

        conversion = std::move(sConversion_);
        width = newWidth;
        precision = newPrecision;
        conversionHash = newHash;
        ComputeStringFlags();
    }

    void ComputeStringFlags()
    {
        isString = type == FIELD_TYPE::STRING || conversionHash == CalculateBlockCrc32("s") || conversionHash == CalculateBlockCrc32("S");
        isCsv = !isString && conversionHash != CalculateBlockCrc32("Z") && conversionHash != CalculateBlockCrc32("P");
    }

    using Ptr = std::shared_ptr<BaseField>;
    using ConstPtr = std::shared_ptr<const BaseField>;

  protected:
    //----------------------------------------------------------------------------
    //! \brief Virtual hook used by `operator==` after a runtime-type match.
    //! Subclasses override to compare their own members in addition to the
    //! base class fields.
    //----------------------------------------------------------------------------
    [[nodiscard]] virtual bool equalsImpl(const BaseField& other) const
    {
        return name == other.name && type == other.type && description == other.description && conversion == other.conversion &&
               bitMaskId == other.bitMaskId && dataType == other.dataType && defaultValue == other.defaultValue;
    }
};

//-----------------------------------------------------------------------
//! \struct EnumField
//! \brief Struct containing elements of enum fields in the UI DB.
//-----------------------------------------------------------------------
struct EnumField : BaseField
{
    std::string enumId;
    EnumDefinition::ConstPtr enumDef{nullptr}; // cached

    EnumField() = default;

    EnumField(std::string name_, FIELD_TYPE type_, std::string conversion_, DATA_TYPE eDataTypeName_, std::string enumId_)
        : BaseField(std::move(name_), type_, std::move(conversion_), eDataTypeName_), enumId(std::move(enumId_))
    {
    }

    [[nodiscard]] std::shared_ptr<BaseField> clone() const override { return std::make_shared<EnumField>(*this); }

    using Ptr = std::shared_ptr<EnumField>;
    using ConstPtr = std::shared_ptr<const EnumField>;

  protected:
    [[nodiscard]] bool equalsImpl(const BaseField& other) const override
    {
        if (!BaseField::equalsImpl(other)) { return false; }
        const auto& o = static_cast<const EnumField&>(other);
        return enumId == o.enumId;
    }
};

//-----------------------------------------------------------------------
//! \struct ArrayField
//! \brief Struct containing elements of array fields in the UI DB.
//-----------------------------------------------------------------------
struct ArrayField : BaseField
{
    uint32_t arrayLength{0};
    std::string arrayLengthRef;
    uint8_t arrayLengthFieldSize{0}; // in bytes, only for variable-length and field arrays

    ArrayField() = default;

    ArrayField(std::string name_, FIELD_TYPE type_, std::string conversion_, DATA_TYPE eDataTypeName_, uint32_t arrayLength_)
        : BaseField(std::move(name_), type_, std::move(conversion_), eDataTypeName_), arrayLength(arrayLength_)
    {
    }

    [[nodiscard]] std::shared_ptr<BaseField> clone() const override { return std::make_shared<ArrayField>(*this); }

    using Ptr = std::shared_ptr<ArrayField>;
    using ConstPtr = std::shared_ptr<const ArrayField>;

  protected:
    [[nodiscard]] bool equalsImpl(const BaseField& other) const override
    {
        if (!BaseField::equalsImpl(other)) { return false; }
        const auto& o = static_cast<const ArrayField&>(other);
        return arrayLength == o.arrayLength && arrayLengthRef == o.arrayLengthRef && arrayLengthFieldSize == o.arrayLengthFieldSize;
    }
};

struct FieldInfo
{
    size_t fixedFieldBytes{0};
    size_t varFieldCount{0};
    std::vector<BaseField::ConstPtr> messageOrderedFields; // vector of field definitions in the order they are encoded in the message

    // ---------------------------------------------------------------------------
    //! \brief Get a field definition by name.
    //!
    //! \param[in] fieldName_ The name of the field definition to retrieve.
    //! \return A constant pointer to the field definition if found, nullptr otherwise.
    // ---------------------------------------------------------------------------
    BaseField::ConstPtr GetFieldDefByName(const std::string& fieldName_) const
    {
        const auto it = std::find_if(messageOrderedFields.begin(), messageOrderedFields.end(),
                                     [&fieldName_](const BaseField::ConstPtr& fieldDef) { return fieldDef->name == fieldName_; });
        if (it == messageOrderedFields.end()) { return nullptr; }
        return *it;
    }

    [[nodiscard]] std::shared_ptr<FieldInfo> clone() const
    {
        auto copy = std::make_shared<FieldInfo>();
        copy->fixedFieldBytes = fixedFieldBytes;
        copy->varFieldCount = varFieldCount;
        copy->messageOrderedFields.reserve(messageOrderedFields.size());
        for (const auto& f : messageOrderedFields) { copy->messageOrderedFields.push_back(f ? f->clone() : nullptr); }
        return copy;
    }

    using Ptr = std::shared_ptr<FieldInfo>;
    using ConstPtr = std::shared_ptr<const FieldInfo>;
};

FieldInfo::ConstPtr BuildFieldInfo(std::vector<BaseField::Ptr> fields, std::string messageFamily = "");

//-----------------------------------------------------------------------
//! \struct FieldArrayField
//! \brief Struct containing elements of field array fields in the UI DB.
//-----------------------------------------------------------------------
struct FieldArrayField : ArrayField
{
    uint32_t fieldSize{0}; // cached
    FieldInfo::ConstPtr fieldInfo;

    FieldArrayField() = default;

    FieldArrayField(std::string name_, FIELD_TYPE type_, std::string conversion_, DATA_TYPE eDataTypeName_, uint32_t arrayLength_,
                    FieldInfo::ConstPtr fields_)
        : ArrayField(std::move(name_), type_, std::move(conversion_), eDataTypeName_, arrayLength_), fieldInfo(std::move(fields_))
    {
        uint32_t childTotal = 0;
        for (const auto& f : fieldInfo->messageOrderedFields)
        {
            if (!f) { continue; }
            switch (f->type)
            {
            case FIELD_TYPE::SIMPLE:
            case FIELD_TYPE::ENUM: childTotal += f->dataType.length; break;
            case FIELD_TYPE::FIXED_LENGTH_ARRAY:
            case FIELD_TYPE::VARIABLE_LENGTH_ARRAY:
            case FIELD_TYPE::STRING:
                if (const auto* a = dynamic_cast<const ArrayField*>(f.get())) { childTotal += f->dataType.length * a->arrayLength; }
                break;
            default: break;
            }
        }
        fieldSize = arrayLength * childTotal;
    }

    [[nodiscard]] std::shared_ptr<BaseField> clone() const override
    {
        auto copy = std::make_shared<FieldArrayField>(*this);
        copy->fieldInfo = fieldInfo->clone();
        return copy;
    }

    using Ptr = std::shared_ptr<FieldArrayField>;
    using ConstPtr = std::shared_ptr<const FieldArrayField>;

  protected:
    [[nodiscard]] bool equalsImpl(const BaseField& other) const override
    {
        if (!ArrayField::equalsImpl(other)) { return false; }
        const auto& o = static_cast<const FieldArrayField&>(other);
        if (fieldInfo->messageOrderedFields.size() != o.fieldInfo->messageOrderedFields.size()) { return false; }
        for (size_t i = 0; i < fieldInfo->messageOrderedFields.size(); ++i)
        {
            const bool lhs_null = !fieldInfo->messageOrderedFields[i];
            const bool rhs_null = !o.fieldInfo->messageOrderedFields[i];
            if (lhs_null != rhs_null) { return false; }
            if (!lhs_null && *fieldInfo->messageOrderedFields[i] != *o.fieldInfo->messageOrderedFields[i]) { return false; }
        }
        return true;
    }
};

// ---------------------------------------------------------------------------
//! \brief A visitor that calls the given function with a type tag corresponding
//!     to the data type of the given BaseField.
//!
//! \details This function is useful for performing type-specific operations on
//!     fields without knowing their types at compile time and without wrapping
//!     the field values in a variant.
//!
//! \param[in] fd_ The BaseField whose data type is to be visited.
//! \param[in] visitor The function to call with the type tag.
// ---------------------------------------------------------------------------
template <typename Fn> inline void SimpleTypeVisitor(const BaseField& fd_, Fn&& visitor)
{
    if (fd_.type == FIELD_TYPE::ENUM)
    {
        switch (fd_.dataType.length)
        {
        case 1: visitor(int8_t{}); break;
        case 2: visitor(int16_t{}); break;
        case 4: visitor(int32_t{}); break;
        default: throw std::runtime_error("SimpleTypeVisitor(): unsupported enum width");
        }
        return;
    }

    switch (fd_.dataType.name)
    {
    case DATA_TYPE::BOOL: visitor(bool{}); break;
    case DATA_TYPE::CHAR: visitor(int8_t{}); break;
    case DATA_TYPE::HEXBYTE: [[fallthrough]];
    case DATA_TYPE::UCHAR: visitor(uint8_t{}); break;
    case DATA_TYPE::SHORT: visitor(int16_t{}); break;
    case DATA_TYPE::USHORT: visitor(uint16_t{}); break;
    case DATA_TYPE::LONG: [[fallthrough]];
    case DATA_TYPE::INT: visitor(int32_t{}); break;
    case DATA_TYPE::SATELLITEID: [[fallthrough]];
    case DATA_TYPE::ULONG: [[fallthrough]];
    case DATA_TYPE::UINT: visitor(uint32_t{}); break;
    case DATA_TYPE::LONGLONG: visitor(int64_t{}); break;
    case DATA_TYPE::ULONGLONG: visitor(uint64_t{}); break;
    case DATA_TYPE::FLOAT: visitor(float{}); break;
    case DATA_TYPE::DOUBLE: visitor(double{}); break;
    default: throw std::runtime_error("SimpleTypeVisitor(): unknown or unsupported data type");
    }
}

// ---------------------------------------------------------------------------
//! \brief Convert a value to the type a simple or enum field decodes to.
//! \details Integers must be in range of the field's type, and a BOOL only
//!     takes a bool or an integer of 0 or 1. A floating point value only fits a
//!     floating point type.
//!
//! \param[in] fd_ The BaseField whose type to convert to.
//! \param[in] value_ The value to convert.
//! \return The converted value, or nullopt if the field has no simple data type
//!     or the value doesn't fit it.
// ---------------------------------------------------------------------------
inline std::optional<SimpleValueVariant> ConvertToFieldType(const BaseField& fd_, const SimpleValueVariant& value_)
{
    if (fd_.type == FIELD_TYPE::ENUM)
    {
        if (fd_.dataType.length != 1 && fd_.dataType.length != 2 && fd_.dataType.length != 4) { return std::nullopt; }
    }
    else if (fd_.dataType.name == DATA_TYPE::UNKNOWN) { return std::nullopt; }

    std::optional<SimpleValueVariant> converted;
    SimpleTypeVisitor(fd_, [&](auto tag_) {
        using T = decltype(tag_);
        std::visit(
            [&](const auto v_) {
                using V = std::decay_t<decltype(v_)>;
                if constexpr (std::is_same_v<T, bool>)
                {
                    if constexpr (std::is_same_v<V, bool>) { converted = v_; }
                    else if constexpr (std::is_integral_v<V>)
                    {
                        if (v_ == 0 || v_ == 1) { converted = v_ == 1; }
                    }
                }
                else if constexpr (std::is_floating_point_v<T>)
                {
                    if constexpr (!std::is_same_v<V, bool>) { converted = static_cast<T>(v_); }
                }
                else if constexpr (std::is_integral_v<V> && !std::is_same_v<V, bool>)
                {
                    // Compare as 64-bit values so that mixing signed and unsigned types can't wrap
                    if constexpr (std::is_signed_v<V>)
                    {
                        if (v_ < 0)
                        {
                            if constexpr (std::is_signed_v<T>)
                            {
                                if (static_cast<int64_t>(v_) >= static_cast<int64_t>(std::numeric_limits<T>::min()))
                                {
                                    converted = static_cast<T>(v_);
                                }
                            }
                            return;
                        }
                    }
                    if (static_cast<uint64_t>(v_) <= static_cast<uint64_t>(std::numeric_limits<T>::max())) { converted = static_cast<T>(v_); }
                }
            },
            value_);
    });
    return converted;
}

//-----------------------------------------------------------------------
//! \struct DbMetadata
//! \brief Struct containing metadata about the message database.
//-----------------------------------------------------------------------
struct DbMetadata
{
    std::string subset;
    std::string messageFamily;

    using Ptr = std::shared_ptr<DbMetadata>;
    using ConstPtr = std::shared_ptr<const DbMetadata>;
};

//! Maps a header type name as it appears in the database (e.g. "SHORT") to the integral value stored
//! in MessageDefinition::eMessageType. Registered per message family, since the set of header types
//! and their meanings belong to the family rather than to the database reader.
using HeaderTypeMap = std::unordered_map<std::string, int>;

//! Value assigned to MessageDefinition::eMessageType when a header type cannot be resolved, either
//! because the message family has no registered mapping or because the name is absent from it.
//! Families are expected to number their own default header type 0, so that an unresolved definition
//! falls back to it rather than to a value outside the family's enumeration. (The OEM family maps
//! "STANDARD" to 0.)
constexpr int DEFAULT_HEADER_TYPE = 0;

//-----------------------------------------------------------------------
//! \struct MessageDefinition
//! \brief Struct containing elements of message definitions in the UI
//! DB.
//-----------------------------------------------------------------------
struct MessageDefinition
{
    std::string _id;
    uint32_t logID{0};
    std::string name;
    std::string description;
    std::unordered_map<uint32_t, FieldInfo::ConstPtr> fieldInfo; // map of crc keys to field info
    uint32_t latestMessageCrc{0};
    std::string headerType;
    int eMessageType{DEFAULT_HEADER_TYPE}; // cached; integral form of headerType, resolved against the HeaderTypeMap
                                           // registered for the owning database's message family. Interpret it with
                                           // the family's own accessor (e.g. oem::GetHeaderType) rather than
                                           // comparing raw values, as the numbering is family-specific.

    const FieldInfo& GetMsgDefFromCrc(uint32_t uiMsgDefCrc_) const;

    //----------------------------------------------------------------------------
    //! \brief Compares the non-cached fields. Two `MessageDefinition`s compare
    //! equal if every scalar field matches and every `BaseField::Ptr` in
    //! `fields` dereferences to an equal field (which likewise compares only
    //! non-cached fields). Pointer identity is not required, so a deep-copied
    //! definition compares equal to its source.
    //----------------------------------------------------------------------------
    [[nodiscard]] bool operator==(const MessageDefinition& other) const
    {
        if (_id != other._id || logID != other.logID || name != other.name || description != other.description ||
            latestMessageCrc != other.latestMessageCrc || headerType != other.headerType || fieldInfo.size() != other.fieldInfo.size())
        {
            return false;
        }
        for (const auto& [crc, info] : fieldInfo)
        {
            auto it = other.fieldInfo.find(crc);
            if (it == other.fieldInfo.end()) { return false; }

            const auto& otherInfo = it->second;
            if (info->fixedFieldBytes != otherInfo->fixedFieldBytes || info->varFieldCount != otherInfo->varFieldCount ||
                info->messageOrderedFields.size() != otherInfo->messageOrderedFields.size())
            {
                return false;
            }

            for (size_t i = 0; i < info->messageOrderedFields.size(); ++i)
            {
                const bool lhs_null = !info->messageOrderedFields[i];
                const bool rhs_null = !otherInfo->messageOrderedFields[i];
                if (lhs_null != rhs_null) { return false; }
                if (!lhs_null && *info->messageOrderedFields[i] != *otherInfo->messageOrderedFields[i]) { return false; }
            }
        }
        return true;
    }

    [[nodiscard]] bool operator!=(const MessageDefinition& other) const { return !(*this == other); }

    MessageDefinition() = default;
    ~MessageDefinition() = default;

    MessageDefinition(std::string id_, uint32_t logID_, std::string name_, std::string description_, uint32_t latestMessageCrc_,
                      std::unordered_map<uint32_t, FieldInfo::ConstPtr> fieldInfo_)
        : _id(std::move(id_)), logID(logID_), name(std::move(name_)), description(std::move(description_)), fieldInfo(std::move(fieldInfo_)),
          latestMessageCrc(latestMessageCrc_)
    {
    }

    //----------------------------------------------------------------------------
    //! \brief Deep copy. The default copy would alias every `BaseField::Ptr`
    //! in `fields`; this walks each variant and replaces it with
    //! `field->clone()` so the new definition shares no field storage with
    //! the source.
    //----------------------------------------------------------------------------
    MessageDefinition(const MessageDefinition& other)
        : _id(other._id), logID(other.logID), name(other.name), description(other.description), latestMessageCrc(other.latestMessageCrc),
          headerType(other.headerType), eMessageType(other.eMessageType)
    {
        for (const auto& [crc, otherFieldInfoPtr] : other.fieldInfo) { fieldInfo[crc] = otherFieldInfoPtr->clone(); }
    }

    MessageDefinition& operator=(const MessageDefinition& other)
    {
        if (this == &other) { return *this; }
        _id = other._id;
        logID = other.logID;
        name = other.name;
        description = other.description;
        latestMessageCrc = other.latestMessageCrc;
        headerType = other.headerType;
        eMessageType = other.eMessageType;
        fieldInfo.clear();
        for (const auto& [crc, otherFieldInfoPtr] : other.fieldInfo) { fieldInfo[crc] = otherFieldInfoPtr->clone(); }
        return *this;
    }

    MessageDefinition(MessageDefinition&&) = default;
    MessageDefinition& operator=(MessageDefinition&&) = default;

    using Ptr = std::shared_ptr<MessageDefinition>;
    using ConstPtr = std::shared_ptr<const MessageDefinition>;
};

//============================================================================
//! \class MessageDatabase
//! \brief Holds the definitions of NovAtel messages and enums.
//============================================================================
class MessageDatabase
{
  protected:
    DbMetadata::Ptr pDbMetadata;
    std::vector<MessageDefinition::ConstPtr> vMessageDefinitions;
    std::vector<EnumDefinition::ConstPtr> vEnumDefinitions;
    std::unordered_map<std::string_view, MessageDefinition::ConstPtr> mMessageName;
    std::unordered_map<int32_t, MessageDefinition::ConstPtr> mMessageId;
    std::unordered_map<std::string_view, EnumDefinition::ConstPtr> mEnumName;
    std::unordered_map<std::string_view, EnumDefinition::ConstPtr> mEnumId;
    std::vector<BitMaskMap::ConstPtr> vBitMasks;
    std::unordered_map<std::string_view, BitMaskMap::ConstPtr> mBitMaskName;
    std::unordered_map<std::string_view, BitMaskMap::ConstPtr> mBitMaskId;

  public:
    //----------------------------------------------------------------------------
    //! \brief A constructor for the MessageDatabase class.
    //----------------------------------------------------------------------------
    MessageDatabase() = default;

    //----------------------------------------------------------------------------
    //! \brief A constructor for the MessageDatabase class.
    //
    //! \param[in] vMessageDefinitions_ A vector of message definitions
    //! \param[in] vEnumDefinitions_ A vector of enum definitions
    //----------------------------------------------------------------------------
    MessageDatabase(std::vector<MessageDefinition::ConstPtr> vMessageDefinitions_, std::vector<EnumDefinition::ConstPtr> vEnumDefinitions_)
        : vMessageDefinitions(std::move(vMessageDefinitions_)), vEnumDefinitions(std::move(vEnumDefinitions_))
    {
        GenerateEnumMappings();
        GenerateMessageMappings();
    }

    //----------------------------------------------------------------------------
    //! \brief A constructor for the MessageDatabase class.
    //
    //! \note This constructor does not recompute the FieldInfo or eMessageType of
    //!     the given message definitions. The caller is responsible for ensuring
    //!     that each definition's FieldInfo and eMessageType are valid for the given
    //!     message family. (The JSON DB reader computes both before using this
    //!     constructor.)
    //
    //! \param[in] vMessageDefinitions_ A vector of message definitions
    //! \param[in] vEnumDefinitions_ A vector of enum definitions
    //! \param[in] pDbMetadata_ Database metadata
    //! \param[in] vBitMasks_ A vector of bitmask maps
    //----------------------------------------------------------------------------
    MessageDatabase(std::vector<MessageDefinition::ConstPtr> vMessageDefinitions_, std::vector<EnumDefinition::ConstPtr> vEnumDefinitions_,
                    DbMetadata::Ptr pDbMetadata_, std::vector<BitMaskMap::ConstPtr> vBitMasks_ = {})
        : pDbMetadata(std::move(pDbMetadata_)), vMessageDefinitions(std::move(vMessageDefinitions_)), vEnumDefinitions(std::move(vEnumDefinitions_)),
          vBitMasks(std::move(vBitMasks_))
    {
        GenerateEnumMappings();
        GenerateBitMaskMappings();
        GenerateMessageMappings();
    }

    //----------------------------------------------------------------------------
    //! \brief Destructor for the MessageDatabase class.
    //----------------------------------------------------------------------------
    virtual ~MessageDatabase() = default;

    //----------------------------------------------------------------------------
    //! \brief Merge the message, enum and bitmask definitions from another MessageDatabase into this one.
    //
    //! \param[in] other_ The other MessageDatabase object to merge.
    //----------------------------------------------------------------------------
    void Merge(const MessageDatabase& other_)
    {
        AppendEnumerations(other_.vEnumDefinitions);
        AppendBitMasks(other_.vBitMasks);
        AppendMessages(other_.vMessageDefinitions);
    }

    //----------------------------------------------------------------------------
    //! \brief Append a list of message definitions to the database.
    //
    //! \note All of the given definitions are deep-copied into the database so
    //!     their FieldInfo and eMessageType can be rebuilt without corrupting the
    //!     source definitions.
    //
    //! \param[in] vMessageDefinitions_ A vector of message definitions
    //----------------------------------------------------------------------------
    void AppendMessages(const std::vector<MessageDefinition::ConstPtr>& vMessageDefinitions_)
    {
        const std::string messageFamily = pDbMetadata ? pDbMetadata->messageFamily : "";

        for (const auto& msgDef : vMessageDefinitions_)
        {
            RemoveMessage(msgDef->logID);

            MessageDefinition::Ptr copy = std::make_shared<MessageDefinition>(*msgDef);

            // Re-resolve the header type so it is numbered according to our message family, not the source's
            copy->eMessageType = ResolveHeaderType(messageFamily, copy->headerType);

            // Rebuild FieldInfo to ensure field indices match our message family
            for (const auto& [crc, fields] : copy->fieldInfo)
            {
                // BaseFields were already deep-copied by the MessageDefinition copy constructor, but we need to
                // cast off constness to rebuild field definitions with this DB's message family.
                std::vector<BaseField::Ptr> fieldVec;
                fieldVec.reserve(fields->messageOrderedFields.size());
                for (const auto& f : fields->messageOrderedFields) { fieldVec.emplace_back(std::const_pointer_cast<BaseField>(f)); }
                copy->fieldInfo[crc] = BuildFieldInfo(std::move(fieldVec), messageFamily);
            }

            vMessageDefinitions.push_back(copy);
        }
        GenerateMessageMappings();
    }

    //----------------------------------------------------------------------------
    //! \brief Append a list of enum definitions to the database.
    //
    //! \param[in] vEnumDefinitions_ A vector of enum definitions
    //----------------------------------------------------------------------------
    void AppendEnumerations(const std::vector<EnumDefinition::ConstPtr>& vEnumDefinitions_)
    {
        for (const auto& enmDef : vEnumDefinitions_)
        {
            RemoveEnumeration(enmDef->name);
            vEnumDefinitions.push_back(enmDef);
            mEnumName[enmDef->name] = enmDef;
            mEnumId[enmDef->_id] = enmDef;
        }
    }

    //----------------------------------------------------------------------------
    //! \brief Append a list of bitmask definitions to the database.
    //
    //! A definition replaces any existing definition with the same name.
    //
    //! \note All of the given definitions are copied into the database so their
    //!     enum references can be resolved without modifying the source definitions.
    //
    //! \param[in] vBitMasks_ A vector of bitmask definitions
    //! \return The copies stored in the database, in the order given.
    //----------------------------------------------------------------------------
    std::vector<BitMaskMap::ConstPtr> AppendBitMasks(const std::vector<BitMaskMap::ConstPtr>& vBitMasks_)
    {
        std::vector<BitMaskMap::ConstPtr> stored;
        stored.reserve(vBitMasks_.size());
        for (const auto& bitMask : vBitMasks_)
        {
            RemoveBitMask(bitMask->name);

            auto copy = std::make_shared<BitMaskMap>(*bitMask);
            MapBitMaskEnums(*copy);

            vBitMasks.push_back(copy);
            mBitMaskName[copy->name] = copy;
            mBitMaskId[copy->_id] = copy;
            stored.push_back(std::move(copy));
        }
        return stored;
    }

    //----------------------------------------------------------------------------
    //! \brief Append a message Json DB from the provided filepath.
    //
    //! \param[in] iMsgId_ The message ID
    //----------------------------------------------------------------------------
    void RemoveMessage(uint32_t iMsgId_);

    //----------------------------------------------------------------------------
    //! \brief Append an enumeration Json DB from the provided filepath.
    //
    //! \param[in] strEnumeration_ The enumeration name
    //----------------------------------------------------------------------------
    void RemoveEnumeration(std::string_view strEnumeration_);

    //----------------------------------------------------------------------------
    //! \brief Remove a bitmask definition from the database.
    //
    //! \param[in] strBitMask_ The bitmask name
    //----------------------------------------------------------------------------
    void RemoveBitMask(std::string_view strBitMask_);

    //----------------------------------------------------------------------------
    //! \brief Get a UI DB message definition for the provided message name.
    //
    //! \param[in] strMsgName_ A string containing the message name.
    //----------------------------------------------------------------------------
    [[nodiscard]] MessageDefinition::ConstPtr GetMsgDef(std::string_view strMsgName_) const;

    //----------------------------------------------------------------------------
    //! \brief Get a UI DB message definition for the provided message ID.
    //
    //! \param[in] iMsgId_ The message ID.
    //----------------------------------------------------------------------------
    [[nodiscard]] MessageDefinition::ConstPtr GetMsgDef(int32_t iMsgId_) const;

    //----------------------------------------------------------------------------
    //! \brief Get a non-owning pointer to the message definition for the provided message ID.
    //
    //! Unlike GetMsgDef this copies no shared_ptr which
    //! makes it suited to hot paths that do not need to maintiain ownership.
    //
    //! \param[in] iMsgId_ The message ID.
    //! \return A pointer to the definition, or nullptr if the ID is not in the database.
    //----------------------------------------------------------------------------
    [[nodiscard]] const MessageDefinition* GetMsgDefRaw(const int32_t iMsgId_) const
    {
        const auto it = mMessageId.find(iMsgId_);
        return it != mMessageId.end() ? it->second.get() : nullptr;
    }

    //----------------------------------------------------------------------------
    //! \brief Convert a message name string to a message ID number.
    //
    //! \param[in] sMsgName_ The message name string
    //----------------------------------------------------------------------------
    [[nodiscard]] uint32_t MsgNameToMsgId(std::string_view sMsgName_) const;

    //----------------------------------------------------------------------------
    //! \brief Convert a message ID number to a message name string.
    //
    //! \param[in] uiMessageId_ The message ID number
    //----------------------------------------------------------------------------
    [[nodiscard]] std::string MsgIdToMsgName(uint32_t uiMessageId_) const;

    //----------------------------------------------------------------------------
    //! \brief Get a UI DB enum definition for the provided enum ID.
    //
    //! \param[in] sEnumId_ The enum ID.
    //----------------------------------------------------------------------------
    [[nodiscard]] EnumDefinition::ConstPtr GetEnumDefId(const std::string& sEnumId_) const
    {
        const auto it = mEnumId.find(sEnumId_);
        return it != mEnumId.end() ? it->second : nullptr;
    }

    //----------------------------------------------------------------------------
    //! \brief Get a UI DB enum definition for the provided enum name.
    //
    //! \param[in] sEnumName_ The enum name.
    //----------------------------------------------------------------------------
    [[nodiscard]] EnumDefinition::ConstPtr GetEnumDefName(const std::string& sEnumName_) const
    {
        auto it = mEnumName.find(sEnumName_);
        return it != mEnumName.end() ? it->second : nullptr;
    }

    //----------------------------------------------------------------------------
    //! \brief Returns all defined enums.
    //----------------------------------------------------------------------------
    [[nodiscard]] const std::vector<EnumDefinition::ConstPtr>& EnumDefinitions() const { return vEnumDefinitions; }

    //----------------------------------------------------------------------------
    //! \brief Returns all defined message types.
    //----------------------------------------------------------------------------
    [[nodiscard]] const std::vector<MessageDefinition::ConstPtr>& MessageDefinitions() const { return vMessageDefinitions; }

    //----------------------------------------------------------------------------
    //! \brief Get a bitmask definition for the provided bitmask ID.
    //
    //! \param[in] sBitMaskId_ The bitmask ID.
    //! \return The definition, or nullptr if the ID is not in the database.
    //----------------------------------------------------------------------------
    [[nodiscard]] BitMaskMap::ConstPtr GetBitMaskDefId(const std::string& sBitMaskId_) const
    {
        const auto it = mBitMaskId.find(sBitMaskId_);
        return it != mBitMaskId.end() ? it->second : nullptr;
    }

    //----------------------------------------------------------------------------
    //! \brief Get a bitmask definition for the provided bitmask name.
    //
    //! \param[in] sBitMaskName_ The bitmask name.
    //! \return The definition, or nullptr if the name is not in the database.
    //----------------------------------------------------------------------------
    [[nodiscard]] BitMaskMap::ConstPtr GetBitMaskDefName(const std::string& sBitMaskName_) const
    {
        const auto it = mBitMaskName.find(sBitMaskName_);
        return it != mBitMaskName.end() ? it->second : nullptr;
    }

    //----------------------------------------------------------------------------
    //! \brief Returns all defined bitmasks.
    //----------------------------------------------------------------------------
    [[nodiscard]] const std::vector<BitMaskMap::ConstPtr>& BitMasks() const { return vBitMasks; }

    //----------------------------------------------------------------------------
    //! \brief Returns DB metadata.
    //----------------------------------------------------------------------------
    [[nodiscard]] DbMetadata::ConstPtr GetDbMetadata() const { return pDbMetadata; }

    //----------------------------------------------------------------------------
    //! \brief Sets the message family on the DB metadata, creating it if absent.
    //!     Rebuilds FieldInfo and re-resolves eMessageType for every MessageDefinition
    //!     in the database to ensure field indices and header types match the new
    //!     message family.
    //----------------------------------------------------------------------------
    void SetMessageFamily(const std::string& messageFamily_)
    {
        if (!pDbMetadata) { pDbMetadata = std::make_shared<DbMetadata>(); }
        pDbMetadata->messageFamily = messageFamily_;
        const auto previousMessageDefinitions = std::move(vMessageDefinitions);
        vMessageDefinitions.clear();
        AppendMessages(previousMessageDefinitions); // Rebuild FieldInfo for all messages with the new message family
    }

    //----------------------------------------------------------------------------
    //! \brief Registers an alignment function for a given message family.
    //!
    //! \param[in] messageFamily_ The message family for which to register the alignment function
    //! \param[in] fn The alignment function to register, which takes the field length,
    //!     a pointer to the start of the message body, and a pointer to the current position,
    //!     and returns the number of bytes to move forward to align the field.
    //----------------------------------------------------------------------------
    static void RegisterAlignmentFunction(std::string messageFamily_, std::function<size_t(const size_t, const uintptr_t, const uintptr_t)> fn);

    //----------------------------------------------------------------------------
    //! \brief Retrieves the alignment functions map.
    //! \return A reference to the map of message family names to their corresponding alignment functions.
    //----------------------------------------------------------------------------
    static std::unordered_map<std::string, std::function<size_t(const size_t, const uintptr_t, const uintptr_t)>>& GetAlignmentFunctions();

    //----------------------------------------------------------------------------
    //! \brief A no-op alignment function that always returns 0.
    //----------------------------------------------------------------------------
    static size_t NoAlign(size_t, const uintptr_t, const uintptr_t) noexcept { return 0; }

    //----------------------------------------------------------------------------
    //! \brief Registers a header type mapping for a given message family.
    //!
    //! The mapping is what turns each message definition's `headerType` string into
    //! the integral `eMessageType` it caches. Registering replaces any mapping
    //! previously registered for the same family. Databases already loaded are not
    //! revisited, so families must register before their databases are read.
    //!
    //! \param[in] messageFamily_ The message family the mapping applies to.
    //! \param[in] headerTypes_ Maps each header type name to its integral value. The
    //!     values are family-defined and are expected to match the family's own
    //!     header type enumeration, with the family's default header type numbered
    //!     `DEFAULT_HEADER_TYPE` so that unresolvable names fall back to it.
    //----------------------------------------------------------------------------
    static void RegisterHeaderTypeMapping(std::string messageFamily_, HeaderTypeMap headerTypes_);

    //----------------------------------------------------------------------------
    //! \brief Retrieves the header type mappings map.
    //! \return A reference to the map of message family names to their header type mappings.
    //----------------------------------------------------------------------------
    static std::unordered_map<std::string, HeaderTypeMap>& GetHeaderTypeMappings();

    //----------------------------------------------------------------------------
    //! \brief Resolves a header type name to the integral value registered for a message family.
    //!
    //! \param[in] messageFamily_ The message family to resolve against.
    //! \param[in] headerType_ The header type name, as it appears in the database.
    //! \return The mapped value, or `DEFAULT_HEADER_TYPE` when the family has no
    //!     registered mapping or the mapping does not contain the given name.
    //----------------------------------------------------------------------------
    [[nodiscard]] static int ResolveHeaderType(const std::string& messageFamily_, const std::string& headerType_);

  protected:
    virtual void GenerateEnumMappings()
    {
        for (auto& enm : vEnumDefinitions)
        {
            mEnumName[enm->name] = enm;
            mEnumId[enm->_id] = enm;
        }
    }

    virtual void GenerateBitMaskMappings()
    {
        mBitMaskName.clear();
        mBitMaskId.clear();
        for (auto& bitMask : vBitMasks)
        {
            // Definitions are stored as ConstPtr but enumDef is populated after loading DBs.
            MapBitMaskEnums(*std::const_pointer_cast<BitMaskMap>(bitMask));
            mBitMaskName[bitMask->name] = bitMask;
            mBitMaskId[bitMask->_id] = bitMask;
        }
    }

    virtual void GenerateMessageMappings()
    {
        // Must clear maps here as previous string_view keys could belong to old message definitions
        mMessageName.clear();
        mMessageId.clear();
        for (auto& msg : vMessageDefinitions)
        {
            mMessageName[msg->name] = msg;
            mMessageId[msg->logID] = msg;

            for (const auto& item : msg->fieldInfo)
            {
                if (!item.second->messageOrderedFields.empty()) { MapMessageEnumFields(item.second->messageOrderedFields); }
            }
        }
    }

  private:
    void MapBitMaskEnums(BitMaskMap& bitMask_) const
    {
        for (auto& mask : bitMask_.masks)
        {
            BitMaskMapEntry& entry = mask.second;
            entry.enumDef = entry.enumId.empty() ? nullptr : GetEnumDefId(entry.enumId);
        }
    }

    void MapMessageEnumFields(const std::vector<BaseField::ConstPtr>& vMsgDefFields_)
    {
        for (const auto& field : vMsgDefFields_)
        {
            // Definitions are stored as ConstPtr but bitMasks is populated after loading DBs.
            if (!field->bitMaskId.empty()) { std::const_pointer_cast<BaseField>(field)->bitMasks = GetBitMaskDefId(field->bitMaskId); }

            if (field->type == FIELD_TYPE::ENUM)
            {
                auto enumField = std::dynamic_pointer_cast<const EnumField>(field);
                if (!enumField) { continue; }

                // Definitions are stored as ConstPtr but enumDef is populated after loading DBs.
                std::const_pointer_cast<EnumField>(enumField)->enumDef = GetEnumDefId(enumField->enumId);
            }
            else if (field->type == FIELD_TYPE::FIELD_ARRAY)
            {
                auto fieldArrayField = std::dynamic_pointer_cast<const FieldArrayField>(field);
                if (!fieldArrayField || fieldArrayField->fieldInfo->messageOrderedFields.empty()) { continue; }
                MapMessageEnumFields(fieldArrayField->fieldInfo->messageOrderedFields);
            }
        }
    }

    //! Remove a bitmask definition and its mappings without re-resolving message fields.
    void RemoveMessageMapping(const MessageDefinition& msg_)
    {
        // Check string against name map
        const auto itName = mMessageName.find(msg_.name);
        if (itName != mMessageName.end()) { mMessageName.erase(itName); }

        const auto itId = mMessageId.find(msg_.logID);
        if (itId != mMessageId.end()) { mMessageId.erase(itId); }
    }

    void RemoveEnumerationMapping(const EnumDefinition& enm_)
    {
        // Check string against name map
        const auto itName = mEnumName.find(enm_.name);
        if (itName != mEnumName.end()) { mEnumName.erase(itName); }

        const auto itId = mEnumId.find(enm_._id);
        if (itId != mEnumId.end()) { mEnumId.erase(itId); }
    }

    std::vector<MessageDefinition::ConstPtr>::iterator GetMessageIt(uint32_t iMsgId_)
    {
        return std::find_if(vMessageDefinitions.begin(), vMessageDefinitions.end(), //
                            [iMsgId_](const auto& elem_) { return elem_->logID == iMsgId_; });
    }

    std::vector<MessageDefinition::ConstPtr>::iterator GetMessageIt(std::string_view strMessage_)
    {
        return std::find_if(vMessageDefinitions.begin(), vMessageDefinitions.end(), //
                            [strMessage_](const auto& elem_) { return elem_->name == strMessage_; });
    }

    std::vector<EnumDefinition::ConstPtr>::iterator GetEnumIt(std::string_view strEnumeration_)
    {
        return std::find_if(vEnumDefinitions.begin(), vEnumDefinitions.end(), //
                            [strEnumeration_](const auto& elem_) { return elem_->name == strEnumeration_; });
    }

  public:
    using Ptr = std::shared_ptr<MessageDatabase>;
    using ConstPtr = std::shared_ptr<const MessageDatabase>;
};

//----------------------------------------------------------------------------
//! \brief Report a missing message definition. Logs at info the first time a
//! given ID is reported on the calling thread, and at debug thereafter.
//
//! \param[in] pclLogger_ The logger to emit the notice through.
//! \param[in] iMsgId_ The message ID with no matching definition.
//----------------------------------------------------------------------------
void LogMissingMsgDef(spdlog::logger& pclLogger_, int32_t iMsgId_);

} // namespace novatel::edie

#endif
