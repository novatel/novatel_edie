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
// ! \file common.hpp
// ===============================================================================

#ifndef DECODERS_COMMON_HPP
#define DECODERS_COMMON_HPP

#include <charconv>
#include <cstdint>
#include <cstring>
#include <iosfwd>
#include <memory>
#include <string>
#include <string_view>

#include <fmt/core.h>
#include <fmt/format.h>

#include "novatel_edie/common/common.hpp"
#include "novatel_edie/decoders/common/message_database.hpp"

namespace novatel::edie {

//-----------------------------------------------------------------------
//! \brief Helper function for safely loading a value of type T from a buffer.
//-----------------------------------------------------------------------
template <typename T, typename BufferType> inline T LoadValueFromBuffer(const BufferType* logBuf_)
{
    static_assert(std::is_trivially_copyable_v<T>, "LoadValueFromBuffer only supports trivially copyable types");
    static_assert(std::is_same_v<BufferType, char> || std::is_same_v<BufferType, unsigned char> || std::is_same_v<BufferType, std::byte> ||
                      std::is_same_v<BufferType, int8_t> || std::is_same_v<BufferType, uint8_t>,
                  "BufferType must be char, unsigned char, std::byte, int8_t, or uint8_t");
    T value;
    std::memcpy(&value, logBuf_, sizeof(T));
    return value;
}

//-----------------------------------------------------------------------
//! \brief Parse all of sToken_ as a number with std::from_chars.
//! \tparam Base The numeric base for integers; ignored for floating-point types.
//! \param[in] sToken_ The token. It is not trimmed, so surrounding whitespace or a leading '+' fails.
//! \return True only if parsing succeeded and consumed every character.
//-----------------------------------------------------------------------
template <int Base = 10, typename T> [[nodiscard]] inline bool FromCharsExact(std::string_view sToken_, T& value_)
{
    const char* pcEnd = sToken_.data() + sToken_.size();
    std::from_chars_result result;
    if constexpr (std::is_integral_v<T>) { result = std::from_chars(sToken_.data(), pcEnd, value_, Base); }
    else { result = std::from_chars(sToken_.data(), pcEnd, value_); }
    return result.ec == std::errc() && result.ptr == pcEnd;
}

inline void ValidateMessageDatabaseFamily(MessageDatabase::ConstPtr pclMessageDb_, std::string_view expectedFamily,
                                          const std::shared_ptr<spdlog::logger>& logger)
{
    if (pclMessageDb_ == nullptr) { return; }

    if (auto dbMeta = pclMessageDb_->GetDbMetadata())
    {
        const auto& family = dbMeta->messageFamily;
        if (!family.empty() && family != expectedFamily)
        {
            SPDLOG_LOGGER_ERROR(logger, "Message database family {} does not match expected family {}", family, expectedFamily);
            throw std::invalid_argument("Message database family does not match expected family");
        }

        if (family.empty()) { SPDLOG_LOGGER_WARN(logger, "Message database family is not present in 'meta' field; cannot verify message family"); }
    }
    else { SPDLOG_LOGGER_WARN(logger, "Message database 'meta' field is missing; cannot verify message family"); }
}

//-----------------------------------------------------------------------
//! \enum STATUS
//! \brief Enumeration for status codes returned from EDIE components.
//-----------------------------------------------------------------------
enum class STATUS
{
    SUCCESS,                //!< Successfully found a frame in the framer buffer.
    FAILURE,                //!< An unexpected failure occurred.
    UNKNOWN,                //!< Could not identify bytes as a protocol.
    INCOMPLETE,             //!< It is possible that a valid frame exists in the frame buffer, but more
                            //!< information is needed.
    INCOMPLETE_MORE_DATA,   //!< The current frame buffer is incomplete but more data is expected.
    NULL_PROVIDED,          //!< A null pointer was provided.
    NO_DATABASE,            //!< No database has been provided to the component.
    NO_DEFINITION,          //!< No definition could be found in the database for the provided message.
    NO_DEFINITION_EMBEDDED, //!< No definition could be found in the database for the embedded
                            //!< message in the RXCONFIG log.
    BUFFER_FULL,            //!< The provided destination buffer is not big enough to contain the frame.
    BUFFER_EMPTY,           //!< The internal circular buffer does not contain any unread bytes
    STREAM_EMPTY,           //!< The input stream is empty.
    UNSUPPORTED,            //!< An attempted operation is unsupported by this component.
    MALFORMED_INPUT,        //!< The input is recognizable, but has unexpected formatting.
    DECOMPRESSION_FAILURE   //!< The RANGECMP log could not be decompressed.
};

constexpr std::string_view StatusToString(const STATUS eStatus_)
{
    switch (eStatus_)
    {
    case STATUS::SUCCESS: return "SUCCESS";
    case STATUS::FAILURE: return "FAILURE";
    case STATUS::INCOMPLETE: return "INCOMPLETE";
    case STATUS::INCOMPLETE_MORE_DATA: return "INCOMPLETE_MORE_DATA";
    case STATUS::NULL_PROVIDED: return "NULL_PROVIDED";
    case STATUS::NO_DATABASE: return "NO_DATABASE";
    case STATUS::NO_DEFINITION: return "NO_DEFINITION";
    case STATUS::NO_DEFINITION_EMBEDDED: return "NO_DEFINITION_EMBEDDED";
    case STATUS::BUFFER_FULL: return "BUFFER_FULL";
    case STATUS::BUFFER_EMPTY: return "BUFFER_EMPTY";
    case STATUS::STREAM_EMPTY: return "STREAM_EMPTY";
    case STATUS::UNSUPPORTED: return "UNSUPPORTED";
    case STATUS::MALFORMED_INPUT: return "MALFORMED_INPUT";
    case STATUS::DECOMPRESSION_FAILURE: return "DECOMPRESSION_FAILURE";
    default: return "UNKNOWN";
    }
}

inline std::ostream& operator<<(std::ostream& os_, const STATUS eStatus_)
{
    os_ << StatusToString(eStatus_);
    return os_;
}

//-----------------------------------------------------------------------
//! \enum ENCODE_FORMAT
//! \brief Used to specify the kind of format to re-encode a decoded
//! message to. Not every encoder supports these types.
//-----------------------------------------------------------------------
enum class ENCODE_FORMAT
{
    FLATTENED_BINARY, //!< NovAtel EDIE "Flattened" binary format. All strings/arrays are padded to
                      //!< maximum length to allow programmatic access.
    ASCII,            //!< NovAtel ASCII. If the log was decoded from a SHORT/compressed format, it will be
                      //!< encoded to the respective SHORT/compressed format.
    ABBREV_ASCII,     //!< NovAtel Abbreviated ASCII.
    BINARY,           //!< NovAtel Binary. If the log was decoded from a SHORT/compressed format, it will be
                      //!< encoded to the respective SHORT/compressed format.
    JSON,             //!< A JSON object. See HTML documentation for information on fields.
    UNSPECIFIED       //!< No encode format was specified.
};

inline ENCODE_FORMAT StringToEncodeFormat(std::string_view sEnumName_)
{
    return sEnumName_ == "FLATTENED_BINARY" ? ENCODE_FORMAT::FLATTENED_BINARY
           : sEnumName_ == "ASCII"          ? ENCODE_FORMAT::ASCII
           : sEnumName_ == "BINARY"         ? ENCODE_FORMAT::BINARY
           : sEnumName_ == "JSON"           ? ENCODE_FORMAT::JSON
           : sEnumName_ == "ABBREV_ASCII"   ? ENCODE_FORMAT::ABBREV_ASCII
                                            : ENCODE_FORMAT::UNSPECIFIED;
}

inline std::string EncodeFormatToString(const ENCODE_FORMAT eFormat_)
{
    switch (eFormat_)
    {
    case ENCODE_FORMAT::FLATTENED_BINARY: return "FLATTENED_BINARY";
    case ENCODE_FORMAT::ASCII: return "ASCII";
    case ENCODE_FORMAT::ABBREV_ASCII: return "ABBREV_ASCII";
    case ENCODE_FORMAT::BINARY: return "BINARY";
    case ENCODE_FORMAT::JSON: return "JSON";
    default: return "UNSPECIFIED";
    }
}

inline std::ostream& operator<<(std::ostream& os_, const ENCODE_FORMAT eFormat_)
{
    os_ << EncodeFormatToString(eFormat_);
    return os_;
}

//-----------------------------------------------------------------------
//! \enum DECODE_FORMAT
//! \brief Represents the format that a message was decoded from.
//-----------------------------------------------------------------------

enum class DECODE_FORMAT : uint8_t
{
    UNKNOWN = 1,
    BINARY,
    ASCII,
    ABB_ASCII,
    JSON,
    NMEA, // TODO: Remove this it does not fit
    ALL   // Used in filters to indicate all filter types : all new enums should be added before this value
};

//-----------------------------------------------------------------------
//! \enum MESSAGE_FORMAT
//! \brief Bit fields to describe message type. See Binary Message
//! Header Structure.
//-----------------------------------------------------------------------
enum class MESSAGE_FORMAT
{
    BINARY = 0b00,
    ASCII = 0b01,
    ABBREV = 0b10,
    RSRVD = 0b11
};

//-----------------------------------------------------------------------
//! \enum MESSAGE_TYPE_MASK
//! \brief Bitmask for Message Type field in Binary logs. See Binary
//! Message Header Structure.
//-----------------------------------------------------------------------
enum class MESSAGE_TYPE_MASK
{
    MEASSRC = 0b00011111,
    MSGFORMAT = 0b01100000,
    RESPONSE = 0b10000000
};

//-----------------------------------------------------------------------
//! \enum MESSAGE_ID_MASK
//! \brief Bitmask for Message ID field in Binary logs. See Binary
//! Message Header Structure.
//-----------------------------------------------------------------------
enum class MESSAGE_ID_MASK
{
    LOGID = 0x00FFFF,
    MEASSRC = static_cast<uint32_t>(MESSAGE_TYPE_MASK::MEASSRC) << 16,
    MSGFORMAT = static_cast<uint32_t>(MESSAGE_TYPE_MASK::MSGFORMAT) << 16,
    RESPONSE = static_cast<uint32_t>(MESSAGE_TYPE_MASK::RESPONSE) << 16
};

//-----------------------------------------------------------------------
//! \enum MEASUREMENT_SOURCE
//! \brief Enumeration for antenna source of measurements for a log.
//-----------------------------------------------------------------------
enum class MEASUREMENT_SOURCE
{
    PRIMARY,
    SECONDARY,
    MAX
};

//-----------------------------------------------------------------------
//! \struct MessageDataStruct
//! \brief Structure containing pointers and length information about a
//! message and its various parts
//-----------------------------------------------------------------------
struct MessageDataStruct
{
    unsigned char* pucMessageHeader{nullptr};
    uint32_t uiMessageHeaderLength{0};
    unsigned char* pucMessageBody{nullptr};
    uint32_t uiMessageBodyLength{0};
    unsigned char* pucMessage{nullptr};
    uint32_t uiMessageLength{0};

    MessageDataStruct() = default;

    MessageDataStruct(unsigned char* pucMessage_, const uint32_t uiLength_, const uint32_t uiHeaderLength_)
        : pucMessageHeader(pucMessage_), uiMessageHeaderLength(uiHeaderLength_), pucMessageBody(pucMessage_ + uiMessageHeaderLength),
          uiMessageBodyLength(uiLength_ - uiHeaderLength_), pucMessage(pucMessage_), uiMessageLength(uiLength_)
    {
    }

    bool operator==(const MessageDataStruct& stOther_) const
    {
        return uiMessageHeaderLength == stOther_.uiMessageHeaderLength && uiMessageBodyLength == stOther_.uiMessageBodyLength &&
               uiMessageLength == stOther_.uiMessageLength && memcmp(pucMessageHeader, stOther_.pucMessageHeader, uiMessageHeaderLength) == 0 &&
               memcmp(pucMessageBody, stOther_.pucMessageBody, uiMessageBodyLength) == 0 &&
               memcmp(pucMessage, stOther_.pucMessage, uiMessageLength) == 0;
    }

    bool operator!=(const MessageDataStruct& stOther_) const { return !(*this == stOther_); }
};

//! Forward declaration for common function headers.
struct EnumDefinition;

//============================================================================
//! \class MetaDataBase
//! \brief Base class for all metadata. Contains data about the data such as header format,
//! GPS week and milliseconds, and message ID.
//============================================================================
struct MetaDataBase
{
    bool bResponse{false};
    DECODE_FORMAT eFormat{DECODE_FORMAT::UNKNOWN};
    uint16_t usWeek{0};
    double dMilliseconds{0.0};
    uint32_t uiLength{0};          //!< Full frame bytes, including checksum/trailer, excluding an optional NUL sentinel; not buffer capacity.
    uint32_t uiBinaryMsgLength{0}; //!< Binary payload bytes from the header, excluding header and frame CRC; unused for ASCII/JSON decoding.
    uint32_t uiHeaderLength{0};    //!< Bytes before the payload; must not exceed uiLength when decoding. Zero for payload-only input and JSON.
    uint16_t usMessageId{0};
    uint32_t uiMessageCrc{0};
    std::string messageName;

    virtual ~MetaDataBase() = default;

    bool operator==(const MetaDataBase& other_) const
    {
        return bResponse == other_.bResponse && eFormat == other_.eFormat && usWeek == other_.usWeek &&
               IsEqual(dMilliseconds, other_.dMilliseconds) && uiLength == other_.uiLength && uiBinaryMsgLength == other_.uiBinaryMsgLength &&
               uiHeaderLength == other_.uiHeaderLength && usMessageId == other_.usMessageId && uiMessageCrc == other_.uiMessageCrc &&
               messageName == other_.messageName;
    }

    virtual std::unique_ptr<MetaDataBase> clone() const { return std::make_unique<MetaDataBase>(*this); }
};

} // namespace novatel::edie

// This allows the STATUS enum to be formatted as a string when used with the fmt library.
template <> struct fmt::formatter<novatel::edie::STATUS> : formatter<std::string_view>
{
    template <typename FormatContext> auto format(novatel::edie::STATUS status, FormatContext& ctx) const
    {
        return formatter<std::string_view>::format(novatel::edie::StatusToString(status), ctx);
    }
};

// Default value to for sibling ID of a message.
constexpr unsigned int NULL_SIBLING_ID = 0;

//-----------------------------------------------------------------------
//! \brief Construct a full message ID from its parts.
//
//! \param[in] uiMessageId_ The base message ID.
//! \param[in] uiSiblingId_ The sibling ID.
//! \param[in] uiMsgFormat_ The message format.
//! \param[in] uiResponse_ If the message is a response.
//
//! \return The constructed message ID.
//! \remark See OEM7 User Documentation on "Binary".
//-----------------------------------------------------------------------
uint32_t CreateMsgId(uint32_t uiMessageId_, uint32_t uiSiblingId_, uint32_t uiMsgFormat_, uint32_t uiResponse_);

//-----------------------------------------------------------------------
//! \brief Unpack a full message ID into its parts.
//
//! \param[in] uiMessageId_ The full message ID to be unpacked.
//! \param[out] usMessageId_ The base message ID.
//! \param[out] uiSiblingId_ The sibling ID.
//! \param[out] uiMsgFormat_ The message format.
//! \param[out] uiResponse_ If the message is a response.
//
//! \remark See OEM7 User Documentation on "Binary".
//-----------------------------------------------------------------------
void UnpackMsgId(uint32_t uiMessageId_, uint16_t& usMessageId_, uint32_t& uiSiblingId_, uint32_t& uiMsgFormat_, uint32_t& uiResponse_);

//-----------------------------------------------------------------------
//! \brief Pack a message type from its parts into an unsigned char.
//
//! \param[in] uiSiblingId_ The sibling ID.
//! \param[in] uiMsgFormat_ The message format.
//! \param[in] uiResponse_ If the message is a response.
//
//! \return A packed message type.
//-----------------------------------------------------------------------
unsigned char PackMsgType(uint32_t uiSiblingId_, uint32_t uiMsgFormat_, uint32_t uiResponse_);

//-----------------------------------------------------------------------
//! \brief Get the name of an enum value in string form.
//
//! \param[in] stEnumDef_ A pointer to the enum definition.
//! \param[in] uiEnum_ The enum value.
//
//! \return The enum in string form.
//-----------------------------------------------------------------------
std::string_view GetEnumString(const novatel::edie::EnumDefinition* stEnumDef_, uint32_t uiEnum_);
std::string_view GetEnumString(const novatel::edie::EnumDefinition::ConstPtr& stEnumDef_, uint32_t uiEnum_);

//-----------------------------------------------------------------------
//! \brief Get the value of an enum string in integer form.
//
//! \param[in] stEnumDef_ A pointer to the enum definition.
//! \param[in] strEnum_ The enum name.
//
//! \return The enum in integer form.
//-----------------------------------------------------------------------
int32_t GetEnumValue(const novatel::edie::EnumDefinition* stEnumDef_, std::string_view strEnum_);
int32_t GetEnumValue(const novatel::edie::EnumDefinition::ConstPtr& stEnumDef_, std::string_view strEnum_);

//-----------------------------------------------------------------------
//! \brief Get the value of a response string in integer form.
//
//! \param[in] stRespDef_ A pointer to the response definition.
//! \param[in] strResp_ The response name.
//
//! \return The response in integer form.
//-----------------------------------------------------------------------
int32_t GetResponseId(const novatel::edie::EnumDefinition* stRespDef_, std::string_view strResp_);
int32_t GetResponseId(const novatel::edie::EnumDefinition::ConstPtr& stRespDef_, std::string_view strResp_);

// ----------------------------------------------------------------------
//! \brief Abbreviated ASCII formatting characters.
//-----------------------------------------------------------------------
constexpr auto ABBREV_ASCII_FORMATTING = std::string_view("< \r\n");

namespace novatel::edie {

//-----------------------------------------------------------------------
//! \struct FrameFormat
//! \brief The characters and lengths that structure a message family's ASCII,
//! abbreviated ASCII and binary frames, as the message decoder sees them.
//-----------------------------------------------------------------------
struct FrameFormat
{
    char asciiTokenDelimiter;               //!< Separates ASCII fields.
    char asciiEndDelimiter;                 //!< Follows the last ASCII field and starts the ASCII trailer.
    size_t asciiTrailerLength;              //!< Bytes after the last ASCII field, from asciiEndDelimiter to frameEnd inclusive.
    char abbrevAsciiTokenDelimiter;         //!< Separates abbreviated ASCII fields.
    char abbrevAsciiSync;                   //!< Starts every abbreviated ASCII line.
    std::string_view abbrevAsciiFormatting; //!< All characters that may surround abbreviated ASCII fields.
    std::string_view frameEnd;              //!< Ends ASCII frames and every abbreviated ASCII line. Must not be empty.
    size_t binaryTrailerLength;             //!< Bytes after the binary message body, e.g. a CRC.
};

} // namespace novatel::edie

//-----------------------------------------------------------------------
//! \struct SatelliteId
//! \brief Provides Satellite number and frequency channel.
//-----------------------------------------------------------------------
struct SatelliteId
{
    uint16_t usPrnOrSlot{0};      //!< PRN/Slot number of satellite.
    int16_t sFrequencyChannel{0}; //!< Frequency channel number.

    bool operator==(const SatelliteId& stOther_) const
    {
        return usPrnOrSlot == stOther_.usPrnOrSlot && sFrequencyChannel == stOther_.sFrequencyChannel;
    }
};

//-----------------------------------------------------------------------
// NovAtel message length defines
//-----------------------------------------------------------------------
//!< FW-defined maximum transmittable message length. (32kB)
constexpr uint32_t MESSAGE_SIZE_MAX = 0x8000;
//!< Undefined message length assumes that the max log size for this format is the maximum message length allowed to be transmitted by the FW.
constexpr uint32_t MAX_ASCII_MESSAGE_LENGTH = MESSAGE_SIZE_MAX;
//!< Undefined message length assumes that the max log size for this format is the maximum message length allowed to be transmitted by the FW.
constexpr uint32_t MAX_BINARY_MESSAGE_LENGTH = MESSAGE_SIZE_MAX;
//!< Undefined message length assumes that the max log size for this format is the maximum message length allowed to be transmitted by the FW.
constexpr uint32_t MAX_SHORT_ASCII_MESSAGE_LENGTH = MESSAGE_SIZE_MAX;
//!< Short Binary message length cannot exceed the log length max value representation defined by the header.
constexpr uint32_t MAX_SHORT_BINARY_MESSAGE_LENGTH = 12 + 255 + 4;
//!< Undefined message length assumes that the max log size for this format is the maximum message length allowed to be transmitted by the FW.
constexpr uint32_t MAX_ABB_ASCII_RESPONSE_LENGTH = MESSAGE_SIZE_MAX;
//!< NovAtel Docs - NMEA Standard Logs: Explicitly states that the maximum allowable is 82 chars.
//!< Numerous internal logs break that standard, so we will use 256here as a safety measure.
constexpr uint32_t MAX_NMEA_MESSAGE_LENGTH = 256; //(82)
//!< The minimum length of a NMEA message should be 11 bytes. $GPGGA*hh<CR><LF>
constexpr uint32_t MIN_NMEA_MESSAGE_LENGTH = 11;

#endif
