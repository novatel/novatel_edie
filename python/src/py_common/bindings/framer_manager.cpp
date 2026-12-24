#include "novatel_edie/decoders/common/framer_manager.hpp"

#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>

#include "py_common/bindings_core.hpp"
#include "py_common/exceptions.hpp"
#include "py_common/framer_manager.hpp"
#include "py_common/init_bindings.hpp"

namespace nb = nanobind;
using namespace nb::literals;
using namespace novatel::edie;

nb::tuple PyFramerManager::PyGetFrame(uint32_t buffer_size, bool peek)
{
    std::vector<char> buffer(buffer_size);
    MetaDataBase* metadata = nullptr;
    STATUS status = peek ? Peek(reinterpret_cast<unsigned char*>(buffer.data()), buffer_size, metadata)
                         : GetFrame(reinterpret_cast<unsigned char*>(buffer.data()), buffer_size, metadata);

    if (status == STATUS::UNKNOWN || status == STATUS::SUCCESS || (status == STATUS::INCOMPLETE && peek))
    {
        auto frame_length = (status != STATUS::UNKNOWN || bMyReportUnknownBytes) ?  metadata->uiLength : 0;
        nb::bytes frame(buffer.data(), frame_length);
        nb::object metadata_copy = nb::cast(metadata->clone().release(), nb::rv_policy::take_ownership);
        if (peek) { return nb::make_tuple(frame, metadata_copy, status == STATUS::SUCCESS); }
        return nb::make_tuple(frame, metadata_copy);
    }

    py_common::throw_exception_from_failing_status(status);
}

nb::tuple PyFramerManager::PyIterGetFrame()
{
    try
    {
        return PyGetFrame(MESSAGE_SIZE_MAX);
    }
    catch (py_common::IncompleteException)
    {
    }
    catch (py_common::IncompleteMoreDataException)
    {
    }
    catch (py_common::BufferEmptyException)
    {
    }
    throw nb::stop_iteration("No more frames detected in buffer");
}

void py_common::init_common_framer_manager(nb::module_& m)
{
    nb::class_<PyFramerManager>(m, "FramerManager")
        // Constructor that accepts a list of strings (framer names)
        .def(nb::init<const std::vector<std::string>>(), "selected_framers"_a, "Constructs a FramerManager with a list of selected framers by name")
        .def("reset_all_framer_states", [](PyFramerManager& self) { self.ResetAllFramerStates(); })
        .def_prop_rw("report_unknown_bytes", &PyFramerManager::GetReportUnknownBytes, &PyFramerManager::SetReportUnknownBytes,
                     "Whether to frame and return undecodable data.")
        .def_prop_ro("available_space", &PyFramerManager::GetAvailableSpace,
                     "The number of bytes in the Framer Manager's internal buffer available for writing new data.")
        .def_prop_ro("active_framer_name", &PyFramerManager::GetActiveFramerName, "The name of the framer that successfully framed the last message")
        .def(
            "write",
            [](PyFramerManager& framer_manager, const nb::bytes& data) {
                return framer_manager.Write(reinterpret_cast<const unsigned char*>(data.c_str()), data.size());
            },
            R"doc(
            Writes data to the Framer's buffer.

            Args:
                data: The data to write to the buffer.
            )doc")
        .def(
            "flush",
            [](PyFramerManager& self, uint32_t length) {
                std::vector<char> buffer(length);
                const uint32_t flushed = self.Flush(reinterpret_cast<unsigned char*>(buffer.data()), length);
                // Flush only copies the bytes out when unknown bytes are reported
                return nb::bytes(buffer.data(), self.GetReportUnknownBytes() ? flushed : 0);
            },
            "length"_a = MESSAGE_SIZE_MAX, nb::sig("def flush(length = MAX_MESSAGE_LENGTH) -> bytes"),
            R"doc(
            Removes bytes from the start of the Framer Manager's internal buffer.

            Args:
                length: The maximum number of bytes to remove. Pass the length from
                    the metadata returned by peek() to consume the peeked bytes.

            Returns:
                The removed bytes, or empty bytes if report_unknown_bytes is False.
            )doc")
        .def(
            "get_frame",
            [](PyFramerManager& self, uint32_t buffer_size) { return self.PyGetFrame(buffer_size, /*peek=*/false); },
            "buffer_size"_a = MESSAGE_SIZE_MAX,
             nb::sig("def get_frame(buffer_size = MAX_MESSAGE_LENGTH) -> tuple[bytes, MetaData]"),
             R"doc(
            Attempts to get a frame from the Framer Manager's buffer.

            Args:
                buffer_size: The maximum number of bytes to use for a framed message.

            Returns:
                The framed data and metadata. metadata.format is UNKNOWN only for
                unknown bytes, which can't be part of any frame.

            Raises:
                BufferEmptyException: There are no more bytes in the internal buffer.
                BufferFullException: The framed message does not fit in the provided
                    buffer size.
                IncompleteException: The framer manager found the start of a message, but
                    there are no more bytes in the internal buffer.
            )doc")
        .def(
            "peek",
            [](PyFramerManager& self, uint32_t buffer_size) { return self.PyGetFrame(buffer_size, /*peek=*/true); },
            "buffer_size"_a = MESSAGE_SIZE_MAX,
             nb::sig("def peek(buffer_size = MAX_MESSAGE_LENGTH) -> tuple[bytes, MetaData, bool]"),
             R"doc(
            Peeks at the Framer Manager's buffer.

            Args:
                buffer_size: The maximum number of bytes to obtain.

            Returns:
                The peeked bytes, their metadata, and known_complete. If the buffer
                begins with a complete/partial frame, the bytes are that frame. If it
                begins with unknown bytes, they are those bytes when
                report_unknown_bytes is True. The bytes are not consumed from the
                internal buffer.

                known_complete is True only if the bytes are a complete frame. It is
                False for unknown bytes and for a frame that may be incomplete, such
                as an abbreviated ASCII message at the end of the buffer, whose end
                isn't known until more data arrives.

                metadata.format is UNKNOWN only for unknown bytes, which can't be part
                of any frame and can be discarded with flush(metadata.length). A
                possibly incomplete frame always has its format, even if only part of
                its sync has arrived.

            Raises:
                BufferEmptyException: There are no more bytes in the internal buffer.
                BufferFullException: The framed message does not fit a buffer of the
                    specified size.
            )doc")
        .def(
            "__iter__", [](nb::handle_t<PyFramerManager> self) { return self; }, nb::sig("def __iter__(self) -> Iterator[tuple[bytes, MetaData]]"),
            R"doc(
            Marks Framer Manager as Iterable.

            Returns:
                The Framer Manager itself as an Iterator.
            )doc")
        .def("__next__", &PyFramerManager::PyIterGetFrame, nb::sig("def __next__(self) -> tuple[bytes, MetaData]"),
             R"doc(
            Attempts to get the next frame from the Framer Manager's buffer.

            Returns:
                The framed data and its metadata.

            Raises:
                StopIteration: There is insufficient data in the Framer Manager's buffer to get a complete frame.
            )doc");
}
