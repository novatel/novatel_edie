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
// ! \file framer_manager.hpp
// ===============================================================================

#ifndef FRAMER_MANAGER_HPP
#define FRAMER_MANAGER_HPP

#include <algorithm>
#include <deque>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "novatel_edie/common/crc.hpp"
#include "novatel_edie/common/fixed_buffer.hpp"
#include "novatel_edie/common/logger.hpp"
#include "novatel_edie/decoders/common/common.hpp"
#include "novatel_edie/decoders/common/framer.hpp"

namespace novatel::edie {

struct FramerEntry
{
    std::string framerName;
    uint32_t framerId;
    std::unique_ptr<FramerBase> framerInstance;
    std::unique_ptr<MetaDataBase> metadataInstance;

    FramerEntry(std::string framerName_, uint32_t framerId_, std::unique_ptr<FramerBase> framerInstance_,
                std::unique_ptr<MetaDataBase> metadataInstance_)
        : framerName(framerName_), framerId(framerId_), framerInstance(std::move(framerInstance_)), metadataInstance(std::move(metadataInstance_))
    {
    }
};

//================================================================================
//! \class FramerManager
//! \brief Provides an interface to operate multiple framers on the same data buffer.
//================================================================================
class FramerManager
{
  public:
    using FramerFactory = std::function<std::unique_ptr<FramerBase>(std::shared_ptr<UCharFixedBuffer>, MetaDataBase&)>;

    //----------------------------------------------------------------------------
    //! \brief Construct a FramerManager with specified framers.
    //!
    //! Creates a FramerManager instance and initializes it with the specified
    //! framers from the registered framer factories.
    //!
    //! \param[in] selectedFramers A list of framer names to initialize. Each name
    //! must match a framer that has been registered via RegisterFramer().
    //!
    //! \sa RegisterFramer()
    //----------------------------------------------------------------------------
    explicit FramerManager(const std::vector<std::string>& selectedFramers = {});

    //----------------------------------------------------------------------------
    //! \brief Add a framer type to the internal registry.
    //
    //! \param[in] framerName_ A name that uniquely identifies the framer type.
    //! \param[in] framerFactory_ A factory function that creates instances of the framer type.
    //! \param[in] metadataConstructor_ A factory function that creates instances of the
    //! metadata for the specified framer type.
    //----------------------------------------------------------------------------
    static void RegisterFramer(const std::string& framerName_,
                               std::function<std::unique_ptr<FramerBase>(std::shared_ptr<UCharFixedBuffer>)> framerFactory_,
                               std::function<std::unique_ptr<MetaDataBase>()> metadataConstructor_);

    //----------------------------------------------------------------------------
    //! \brief Get the MetaData for a specific framer.
    //
    //! \param[in] framerId_ The ID of the framer to get the MetaData for.
    //! \return A pointer to the MetaData for the specified framer.
    //! \return nullptr if the framer is not found.
    //----------------------------------------------------------------------------
    MetaDataBase* GetMetaData(const std::string& framerName_);

    //----------------------------------------------------------------------------
    //! \brief Reset the state of all framers in the framer registry.
    //----------------------------------------------------------------------------
    void ResetAllFramerStates() const;

    //----------------------------------------------------------------------------
    //! \brief Configure the framer manager to return unknown bytes in the provided
    //! buffer.
    //
    //! \param[in] bReportUnknownBytes_ Set to true to return unknown bytes.
    //----------------------------------------------------------------------------
    void SetReportUnknownBytes(const bool bReportUnknownBytes_) { bMyReportUnknownBytes = bReportUnknownBytes_; }

    //----------------------------------------------------------------------------
    //! \brief Get the internal fixed buffer.
    //
    //! \return Shared pointer to the internal fixed buffer object.
    //---------------------------------------------------------------------------
    [[nodiscard]] std::shared_ptr<UCharFixedBuffer> GetFixedBuffer() const { return pclMyFixedBuffer; }

    //----------------------------------------------------------------------------
    //! \brief A destructor for the FramerManager class.
    //----------------------------------------------------------------------------
    ~FramerManager() = default;

    //----------------------------------------------------------------------------
    //! \brief Get the pointer to a FramerEntry Structure for specified framer.
    //
    //! \param[in] framerName_ The name of the framer to get the FramerEntry for.
    //
    //! \return A pointer to the FramerEntry for the specified framer.
    //----------------------------------------------------------------------------
    FramerEntry* GetFramerEntry(const std::string framerName_);

    //----------------------------------------------------------------------------
    //! \brief Get the name of the active framer.
    //
    //! \return The name of the currently active FramerEntry.
    //----------------------------------------------------------------------------
    inline std::string GetActiveFramerName() const { return framerRegistry.front().framerName; }

    //----------------------------------------------------------------------------
    //! \brief Get the id of the active framer.
    //
    //! \return The id of the currently active FramerEntry.
    //----------------------------------------------------------------------------
    inline uint32_t GetActiveFramerId() const { return framerRegistry.front().framerId; }

    //----------------------------------------------------------------------------
    //! \brief Get the id of the given framer.
    //
    //! \return The id belonging to the framer with the given name.
    //----------------------------------------------------------------------------
    static constexpr uint32_t GetFramerId(std::string_view framerName_) { return CalculateBlockCrc32(framerName_); }

    //----------------------------------------------------------------------------
    //! \brief Write new bytes to the internal circular buffer.
    //
    //! \param[in] pucDataBuffer_ The data buffer containing the bytes to be
    //! written into the framer buffer.
    //! \param[in] uiDataBytes_ The number of bytes contained in pucDataBuffer_.
    //
    //! \return The number of bytes written to the internal circular buffer.
    //----------------------------------------------------------------------------
    size_t Write(const unsigned char* pucDataBuffer_, size_t uiDataBytes_) { return pclMyFixedBuffer->write(pucDataBuffer_, uiDataBytes_); }

    //----------------------------------------------------------------------------
    //! \brief Flush bytes from the internal circular buffer.
    //
    //! \param[in] pucBuffer_ The buffer to contain the flushed bytes.
    //! \param[in] uiBufferSize_ The size of the provided buffer.
    //
    //! \return The number of bytes flushed from the internal circular buffer.
    //----------------------------------------------------------------------------
    uint32_t Flush(unsigned char* pucBuffer_, uint32_t uiBufferSize_)
    {
        const uint32_t uiBytesToFlush = std::min(static_cast<uint32_t>(pclMyFixedBuffer->size()), uiBufferSize_);
        HandleUnknownBytes(pucBuffer_, uiBytesToFlush);
        return uiBytesToFlush;
    }

    //----------------------------------------------------------------------------
    //! \brief Get the number of bytes currently available in the internal buffer.
    //!
    //! \return The number of bytes available in the internal circular buffer.
    //----------------------------------------------------------------------------
    [[nodiscard]] size_t GetAvailableSpace() const { return pclMyFixedBuffer->available_space(); }

    //----------------------------------------------------------------------------
    //! \brief Get the internal logger.
    //
    //! \return Shared pointer to the internal logger object.
    //----------------------------------------------------------------------------
    [[nodiscard]] std::shared_ptr<spdlog::logger> GetLogger() const { return pclMyLogger; }

    //----------------------------------------------------------------------------
    //! \brief Get the internal logger.
    //
    //! \param[in] eLevel_ Shared pointer to the internal logger object.
    //----------------------------------------------------------------------------
    void SetLoggerLevel(const spdlog::level::level_enum eLevel_) const { pclMyLogger->set_level(eLevel_); }

    //----------------------------------------------------------------------------
    //! \brief Public interface to GetFrame (hides metadata-only option)
    //! \see GetFrame(unsigned char*, uint32_t, MetaDataBase*&, bool)
    //----------------------------------------------------------------------------
    [[nodiscard]] STATUS GetFrame(unsigned char* pucFrameBuffer_, uint32_t uiFrameBufferSize_, MetaDataBase*& stMetaData_)
    {
        return GetFrame(pucFrameBuffer_, uiFrameBufferSize_, stMetaData_, false);
    }

    //----------------------------------------------------------------------------
    //! \brief Get the next frame from the internal buffer without consuming it. If
    //! the candidate frame is not yet complete, it will return the incomplete frame.
    //! If the buffer begins with unknown bytes, it will return those bytes when
    //! SetReportUnknownBytes is true (the default). Otherwise pucFrameBuffer_ is not
    //! written, but stMetaData_->uiLength still reports the number of unknown bytes.
    //! Unknown bytes are truncated to fit in pucFrameBuffer_. If a frame does not fit,
    //! it returns BUFFER_FULL and pucFrameBuffer_ is not written.
    //!
    //! \note This method uses stMetaData_->uiLength to store the size of the returned
    //! byte sequence, which may be different from the value set by GetFrame. stMetaData_
    //! is not modified when the status is BUFFER_EMPTY or NULL_PROVIDED.
    //!
    //! \return An error code describing the result of framing.
    //! \see GetFrame
    //----------------------------------------------------------------------------
    [[nodiscard]] STATUS Peek(unsigned char* pucFrameBuffer_, uint32_t uiFrameBufferSize_, MetaDataBase*& stMetaData_)
    {
        auto status = GetFrame(pucFrameBuffer_, uiFrameBufferSize_, stMetaData_, true);

        // stMetaData_ is not set when there is nothing to peek at
        if (status == STATUS::BUFFER_EMPTY || status == STATUS::NULL_PROVIDED) { return status; }
        // Legacy OEM Framer does not necessarily set stMetaData_.uiLength to the buffer length for incomplete frames, so we set it here.
        if (status == STATUS::INCOMPLETE) { stMetaData_->uiLength = static_cast<uint32_t>(pclMyFixedBuffer->size()); }

        bool bytesToCopy = stMetaData_->uiLength > 0 && (status != STATUS::UNKNOWN || bMyReportUnknownBytes);
        if (status == STATUS::BUFFER_FULL || (stMetaData_->uiLength > uiFrameBufferSize_ && bytesToCopy))
        {
            status = STATUS::BUFFER_FULL;
        }
        else if (bytesToCopy) { pclMyFixedBuffer->copy_out(pucFrameBuffer_, stMetaData_->uiLength); }

        ResetAllFramerStates();
        return status;
    }

    //----------------------------------------------------------------------------
    //! \brief Get the registered framer factories.
    //
    //! \return A map from framer names to their associated factory functions.
    //----------------------------------------------------------------------------
    static auto GetFramerFactories()
        -> std::unordered_map<std::uint32_t, std::pair<std::function<std::unique_ptr<FramerBase>(std::shared_ptr<UCharFixedBuffer>)>,
                                                       std::function<std::unique_ptr<MetaDataBase>()>>>&;

  protected:
    bool bMyReportUnknownBytes{true};

  private:
    //! NOTE: disable copies and moves.
    FramerManager(const FramerManager&) = delete;
    FramerManager(const FramerManager&&) = delete;
    FramerManager& operator=(const FramerManager&) = delete;
    FramerManager& operator=(const FramerManager&&) = delete;

    MetaDataBase stMyMetaData;

    std::shared_ptr<spdlog::logger> pclMyLogger;
    std::shared_ptr<UCharFixedBuffer> pclMyFixedBuffer;

    void HandleUnknownBytes(unsigned char* pucBuffer_, size_t uiUnknownBytes_) const;

    //----------------------------------------------------------------------------
    //! \brief Attempt to discover a frame from the internal circular buffer if one exists
    //
    //! \param[in] pucFrameBuffer_ The buffer to contain the discovered frame.
    //! \param[in] uiFrameBufferSize_ The size of the provided buffer.
    //! \param[in] bMetadataOnly If true, only metadata will be populated without consuming
    //! the frame from the buffer.
    //
    //! \return The status of the frame discovery.
    //! \see FramerBase::GetFrame
    //----------------------------------------------------------------------------
    [[nodiscard]] STATUS GetFrame(unsigned char* pucFrameBuffer_, uint32_t uiFrameBufferSize_, MetaDataBase*& stMetaData_, bool bMetadataOnly_);

    std::vector<FramerEntry> framerRegistry;
};

} // namespace novatel::edie

#endif // FRAMER_MANAGER_HPP
