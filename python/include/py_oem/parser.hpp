#pragma once

#include "novatel_edie/decoders/oem/parser.hpp"
#include "py_common/bindings_core.hpp"
#include "py_common/message_database.hpp"
#include "py_common/py_message_data.hpp"
#include "py_oem/message_database.hpp"
#include "py_oem/message_db_singleton.hpp"
#include "py_oem/py_message_objects.hpp"

namespace nb = nanobind;

namespace novatel::edie::py_oem {

nb::object HandlePythonReadStatus(STATUS status_, MessageDataStruct& message_data_, py_oem::PyHeader& header_, CompositeField&& message_fields_,
                                  oem::MetaDataStruct& metadata_, py_common::PyMessageDatabase::ConstPtr database_);

class PyParser : public oem::Parser
{
  private:
    py_common::PyMessageDatabase::Ptr pclPyMessageDb;
    oem::MetaDataStruct metadata; // Holds the frame's state across BUFFER_EMPTY returns

  public:
    // inherit constructors
    PyParser(py_common::PyMessageDatabase::Ptr& pclMessageDb_) : Parser(pclMessageDb_->core()), pclPyMessageDb(pclMessageDb_) {}

    nb::object PyRead(bool decode_incomplete);
    nb::object PyIterRead();
    nb::object PyConvert(ENCODE_FORMAT fmt, bool decode_incomplete);
};

class ConversionIterator
{
    PyParser& parser;
    ENCODE_FORMAT fmt;

  public:
    ConversionIterator(PyParser& parser_, ENCODE_FORMAT fmt_) : parser(parser_), fmt(fmt_) {}

    nb::object PyIterConvert();
};

}; // namespace novatel::edie::py_oem
