#pragma once

#include "novatel_edie/decoders/oem/framer.hpp"
#include "py_common/bindings_core.hpp"

namespace nb = nanobind;

namespace novatel::edie::oem {
class PyFramer : public Framer
{
    MetaDataStruct metadata; // Holds the frame's state across INCOMPLETE returns

  public:
    PyFramer() : Framer(){};

    bool GetFrameJson() { return bMyFrameJson; }

    bool GetPayloadOnly() { return bMyPayloadOnly; }

    bool GetReportUnknownBytes() { return bMyReportUnknownBytes; }

    nb::tuple PyGetFrame(uint32_t buffer_size, bool peek = false);

    nb::tuple PyIterGetFrame();
};
} // namespace novatel::edie::oem
