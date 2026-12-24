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
// ! \file framer.hpp
// ===============================================================================

#ifndef NOVATEL_FRAMER_HPP
#define NOVATEL_FRAMER_HPP

#include "novatel_edie/decoders/common/framer.hpp"
#include "novatel_edie/decoders/oem/common.hpp"

namespace novatel::edie::oem {

//============================================================================
//! \class Framer
//! \brief Search bytes for patterns that could be OEM message.
//============================================================================
class Framer : public FramerBase
{
  protected:
    bool bMyFrameJson{false};
    bool bMyPayloadOnly{false};

  private:
    NovAtelFrameState eMyFrameState{NovAtelFrameState::WAITING_FOR_SYNC};

    uint32_t uiMyJsonObjectOpenBraces{0};
    uint32_t uiMyAbbrevAsciiHeaderPosition{0};

    //----------------------------------------------------------------------------
    //! \brief Check if the characters following an '*' fit the CRC format.
    //! \param[in] uiDelimiterPosition_ Position of the CRC delimiter '*'.
    //! \return If a CRLF appears 8 characters after uiDelimiterPosition_.
    //----------------------------------------------------------------------------
    [[nodiscard]] bool IsAsciiCrc(const uint32_t uiDelimiterPosition_) const { return IsCrlf(uiDelimiterPosition_ + OEM4_ASCII_CRC_LENGTH); }

    //----------------------------------------------------------------------------
    //! \brief Check if the characters at the start of the frame buffer fit the
    //! format of an abbreviated ASCII response.
    //! \return If the frame buffer begins with "OK" or "ERROR".
    //----------------------------------------------------------------------------
    [[nodiscard]] bool IsAbbrevAsciiResponse() const
    {
        constexpr uint32_t errorLen = 5;
        constexpr uint32_t okLen = 2;
        const auto& clFrameBuffer = *pclMyBuffer;

        if (uiMyAbbrevAsciiHeaderPosition + okLen < clFrameBuffer.size())
        {
            if (clFrameBuffer[uiMyAbbrevAsciiHeaderPosition + 0] == 'O' && //
                clFrameBuffer[uiMyAbbrevAsciiHeaderPosition + 1] == 'K')
            {
                return true;
            }
        }

        if (uiMyAbbrevAsciiHeaderPosition + errorLen < clFrameBuffer.size())
        {
            if (clFrameBuffer[uiMyAbbrevAsciiHeaderPosition + 0] == 'E' && //
                clFrameBuffer[uiMyAbbrevAsciiHeaderPosition + 1] == 'R' && //
                clFrameBuffer[uiMyAbbrevAsciiHeaderPosition + 2] == 'R' && //
                clFrameBuffer[uiMyAbbrevAsciiHeaderPosition + 3] == 'O' && //
                clFrameBuffer[uiMyAbbrevAsciiHeaderPosition + 4] == 'R')
            {
                return true;
            }
        }

        return false;
    }

    //----------------------------------------------------------------------------
    //! \brief Frame an OEM message from bytes written to the Framer.
    //
    //! \param[out] pucFrameBuffer_ The buffer which the Framer should copy the
    //! framed OEM message to.
    //! \param[in] uiFrameBufferSize_ The length of pucFrameBuffer_.
    //! \param[out] stMetaData_ A MetaDataBase to contain some information
    //! about OEM message frame.
    //! \param [out] bMetadataOnly_ Only populate metadata and do not copy the message.
    //
    //! \return An error code describing the result of framing.
    //!   SUCCESS: An OEM message frame was found.
    //!   NULL_PROVIDED: pucFrameBuffer_ is a null pointer or uiFrameBufferSize_ is 0.
    //!   UNKNOWN: The bytes returned can't be part of any frame, so they can be
    //! discarded. stMetaData_.eFormat is UNKNOWN.
    //!   INCOMPLETE: The framer found what could be an OEM message, but there
    //! are no more bytes in the internal buffer. stMetaData_.eFormat is the
    //! candidate frame's format, never UNKNOWN, even if only part of its sync
    //! has been read.
    //!   BUFFER_EMPTY: There are no more bytes in the internal buffer.
    //!   BUFFER_FULL: pucFrameBuffer_ has no more room for added bytes, according
    //! to the size specified by uiFrameBufferSize_.
    //----------------------------------------------------------------------------
    [[nodiscard]] STATUS GetFrame(unsigned char* pucFrameBuffer_, uint32_t uiFrameBufferSize_, MetaDataBase& stMetaData_,
                                  bool bMetadataOnly_ = false) override;

  public:
    //----------------------------------------------------------------------------
    //! \brief Reset the state of the Framer.
    //----------------------------------------------------------------------------
    void ResetState() override { eMyFrameState = NovAtelFrameState::WAITING_FOR_SYNC; };

    //----------------------------------------------------------------------------
    //! \brief Initialize the attributes of the Framer.
    //----------------------------------------------------------------------------
    void InitAttributes() override
    {
        uiMyAbbrevAsciiHeaderPosition = 0;
        uiMyExpectedMessageLength = 0;
        uiMyExpectedPayloadLength = 0;
        uiMyByteCount = 0;
        uiMyCalculatedCrc32 = 0;
    };

    //----------------------------------------------------------------------------
    //! \brief Should the Framer look for JSON objects in provided bytes?
    //! This setting can be extremely error-prone, as there is no CRC search or
    //! sync bytes, just direct comparisons to '{' and '}' characters.
    //
    //! \param[in] bFrameJson_ true if the Framer should search for JSON objects.
    //----------------------------------------------------------------------------
    void SetFrameJson(const bool bFrameJson_) { bMyFrameJson = bFrameJson_; }

    //----------------------------------------------------------------------------
    //! \brief Should the Framer return only the message payload of messages and
    //! discard the header?
    //
    //! \param[in] bPayloadOnly_ true if the Framer should discard message
    //! headers.
    //!
    //! \note Not supported with Peek or FramerManager: both throw
    //! std::runtime_error while this is set.
    //----------------------------------------------------------------------------
    void SetPayloadOnly(const bool bPayloadOnly_) { bMyPayloadOnly = bPayloadOnly_; }

    //----------------------------------------------------------------------------
    //! \brief A constructor for the Framer class.
    //! \param [in] buffer a shared pointer to the framer manager's fixed buffer.
    //----------------------------------------------------------------------------
    Framer(std::shared_ptr<UCharFixedBuffer> buffer);

    //----------------------------------------------------------------------------
    //! \brief A constructor for the Framer class.
    //----------------------------------------------------------------------------
    Framer();

    //----------------------------------------------------------------------------
    //! \brief Public interface to frame an OEM message - enforces metadata type.
    //
    //! \see GetFrame(unsigned char*, uint32_t, MetaDataBase&, bool)
    //----------------------------------------------------------------------------
    [[nodiscard]] STATUS GetFrame(unsigned char* pucFrameBuffer_, uint32_t uiFrameBufferSize_, MetaDataStruct& stMetaData_)
    {
        return GetFrame(pucFrameBuffer_, uiFrameBufferSize_, stMetaData_, false);
    }
};

} // namespace novatel::edie::oem

#endif // FRAMER_H
