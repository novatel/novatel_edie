import novatel_edie as ne
import novatel_edie.oem as oem
import pytest
from novatel_edie import DECODE_FORMAT, STATUS


class Helper:
    def __init__(self, test_resources_path):
        self.test_resources = test_resources_path
        self.framer_manager = ne.FramerManager(["OEM"])
        self.framer_manager.report_unknown_bytes = True
        pass

    def test_framer_manager_errors(self, expected_error, buffer_size=ne.MAX_MESSAGE_LENGTH):
        pass
        with pytest.raises(expected_error):
            self.framer_manager.get_frame(buffer_size)
            pass

    def test_framer_manager(self, expected_decode_format, length, buffer_size=ne.MAX_MESSAGE_LENGTH, response=False):
        # Arrange
        expected_meta_data = ne.MetaDataBase()
        if length is not None:
            expected_meta_data.length = length
        expected_meta_data.response = response
        expected_meta_data.format = expected_decode_format
        # Act
        _, test_meta_data = self.framer_manager.get_frame(buffer_size)

        # Assert
        compare_metadata(test_meta_data, expected_meta_data, ignore_length=length is None)

    def get_file_contents(self, filename):
        return (self.test_resources / filename).read_bytes()

    def write_bytes_to_framer_manager(self, data):
        assert self.framer_manager.write(data) == len(data)

    def write_file_to_framer(self, filename):
        data = self.get_file_contents(filename)
        self.write_bytes_to_framer_manager(data)


@pytest.fixture(scope="function")
def helper(decoders_test_resources):
    return Helper(decoders_test_resources)


def compare_metadata(test_md, expected_md, ignore_length=False):
    assert test_md.format == expected_md.format, "MetaData format mismatch"
    assert test_md.response == expected_md.response, "MetaData response mismatch"
    assert test_md.week == expected_md.week, "MetaData week mismatch"
    assert test_md.milliseconds == expected_md.milliseconds, "MetaData milliseconds mismatch"
    assert test_md.binary_msg_length == expected_md.binary_msg_length, "MetaData binary_msg_length mismatch"
    if not ignore_length:
        assert test_md.length == expected_md.length, "MetaData length mismatch"
    assert test_md.header_length == expected_md.header_length, "MetaData header_length mismatch"
    assert test_md.message_id == expected_md.message_id, "MetaData message_id mismatch"
    assert test_md.message_crc == expected_md.message_crc, "MetaData message_crc mismatch"
    assert test_md.message_name == expected_md.message_name, "MetaData message_name mismatch"


# -------------------------------------------------------------------------------------------------------
# ASCII Framer Unit Tests
# -------------------------------------------------------------------------------------------------------
def test_ascii_complete(helper):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.ASCII, len(data))


def test_ascii_incomplete(helper):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.IncompleteException)


def test_ascii_sync_error(helper):
    file = "ascii_sync_error.ASC"
    data = helper.get_file_contents(file)
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, ne.MAX_ASCII_MESSAGE_LENGTH, buffer_size=ne.MAX_ASCII_MESSAGE_LENGTH)


def test_ascii_bad_crc(helper):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*ffffffff\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, len(data), buffer_size=len(data))


def test_ascii_run_on_crc(helper):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35ff\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.IncompleteException)


def test_ascii_inadequate_buffer(helper):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    helper.write_bytes_to_framer_manager(data)

    helper.test_framer_manager_errors(ne.BufferFullException, len(data) - 1)
    helper.test_framer_manager(DECODE_FORMAT.ASCII, len(data), len(data))


def test_ascii_byte_by_byte(helper):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    log_size = len(data)
    remaining_bytes = log_size
    while True:
        helper.write_bytes_to_framer_manager(data[log_size - remaining_bytes:][:1])
        remaining_bytes -= 1
        # We have to process the CRC all at the same time, so we can't test byte-by-byte
        # within it
        if remaining_bytes >= oem.OEM4_ASCII_CRC_LENGTH + 2:  # CRC + CRLF
            helper.test_framer_manager_errors(ne.IncompleteException)
        if not remaining_bytes:
            break
    helper.test_framer_manager(DECODE_FORMAT.ASCII, log_size)


def test_ascii_segmented(helper):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    bytes_written = 0
    helper.write_bytes_to_framer_manager(data[bytes_written:][:oem.OEM4_ASCII_SYNC_LENGTH])
    bytes_written += oem.OEM4_ASCII_SYNC_LENGTH
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:70])
    bytes_written += 70
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:135])
    bytes_written += 135
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:1])
    bytes_written += 1
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:oem.OEM4_ASCII_CRC_LENGTH + 2])
    bytes_written += oem.OEM4_ASCII_CRC_LENGTH + 2
    helper.test_framer_manager(DECODE_FORMAT.ASCII, bytes_written)

    assert bytes_written == len(data)


def test_ascii_trick(helper):
    data = b"#TEST;*ffffffff\r\n#;*\r\n#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 17)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 5)
    helper.test_framer_manager(DECODE_FORMAT.ASCII, 217)


def test_abbrev_ascii_segmented(helper):
    data = b"<RAWIMUX ICOM7 0 68.5 FINESTEERING 2222 136132.845 02040120 0dc5 16860\r\n< 04 41 2222 136132.844765 edb7fe00 327412165 - 7829932 13988218 - 498546 213188 - 987039\r\n[COM1]"
    log_size = len(data) - 6  # Remove the [ICOM] from the log size
    bytes_written = 0
    helper.write_bytes_to_framer_manager(data[bytes_written:][:1])  # Sync Byte
    bytes_written += 1
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:69])  # Header with no CRLF
    bytes_written += 69
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:1])  # CR
    bytes_written += 1
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:1])  # LF
    bytes_written += 1
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:89])  # Body
    bytes_written += 89
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:6 + 2])  # CRLF + [COM1]
    bytes_written += 2  # Ignore the [COM1]
    helper.test_framer_manager(DECODE_FORMAT.ABB_ASCII, log_size)
    assert log_size == bytes_written


# -------------------------------------------------------------------------------------------------------
# Binary Framer Unit Tests
# -------------------------------------------------------------------------------------------------------
def test_binary_complete(helper):
    # "<binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0x89])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.BINARY, len(data))


def test_binary_incomplete(helper):
    # "<incomplete binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.IncompleteException)


def test_binary_buffer_full(helper):
    # "<incomplete binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.BufferFullException, len(data) - 1)


def test_binary_sync_error(helper):
    helper.write_file_to_framer("binary_sync_error.BIN")
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, ne.MAX_BINARY_MESSAGE_LENGTH, buffer_size=ne.MAX_BINARY_MESSAGE_LENGTH)


def test_binary_bad_crc(helper):
    # "<binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0xFF])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 57)


def test_binary_run_on_crc(helper):
    # "<binary BESTPOS log>FF"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0x89, 0xFF, 0xFF])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.BINARY, 104)


def test_binary_inadequate_buffer(helper):
    # "<binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0x89])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.BufferFullException, len(data) - 1)
    helper.test_framer_manager(DECODE_FORMAT.BINARY, len(data))


def test_binary_byte_by_byte(helper):
    # "<binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0x89])
    log_size = len(data)
    remaining_bytes = log_size
    expected_meta_data = oem.MetaData()
    expected_meta_data.format = DECODE_FORMAT.UNKNOWN
    while True:
        helper.write_bytes_to_framer_manager(data[log_size - remaining_bytes:][:1])
        remaining_bytes -= 1
        expected_meta_data.length = log_size - remaining_bytes
        if expected_meta_data.length == oem.OEM4_BINARY_SYNC_LENGTH:
            expected_meta_data.format = DECODE_FORMAT.BINARY

        if remaining_bytes > 0:
            helper.test_framer_manager_errors(ne.IncompleteException)
        else:
            break
    expected_meta_data.length = log_size
    helper.test_framer_manager(DECODE_FORMAT.BINARY, log_size)


def test_binary_segmented(helper):
    # "<binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0x89])
    bytes_written = 0
    expected_meta_data = oem.MetaData()
    expected_meta_data.format = DECODE_FORMAT.BINARY
    helper.write_bytes_to_framer_manager(data[bytes_written:][:oem.OEM4_BINARY_SYNC_LENGTH])
    bytes_written += oem.OEM4_BINARY_SYNC_LENGTH
    expected_meta_data.length = bytes_written
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(
        data[bytes_written:][:(oem.OEM4_BINARY_HEADER_LENGTH - oem.OEM4_BINARY_SYNC_LENGTH)])
    bytes_written += (oem.OEM4_BINARY_HEADER_LENGTH - oem.OEM4_BINARY_SYNC_LENGTH)
    expected_meta_data.length = bytes_written
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:72])
    bytes_written += 72
    expected_meta_data.length = bytes_written
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:oem.OEM4_BINARY_CRC_LENGTH])
    bytes_written += oem.OEM4_BINARY_CRC_LENGTH
    expected_meta_data.length = bytes_written
    helper.test_framer_manager(DECODE_FORMAT.BINARY, len(data))


def test_binary_trick(helper):
    # "<binary syncs><binary sync + half header><binary sync byte 1><binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73,
         0xAA, 0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98,
         0x74, 0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00,
         0x00, 0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00,
         0x10, 0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5,
         0x3F, 0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0x89])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 3)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 15)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 1)
    helper.test_framer_manager(DECODE_FORMAT.BINARY, 104)


# -------------------------------------------------------------------------------------------------------
# Short ASCII Framer Unit Tests
# -------------------------------------------------------------------------------------------------------
def test_short_ascii_complete(helper):
    data = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*a5db8c7b\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.ASCII, len(data))


def test_short_ascii_incomplete(helper):
    data = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.IncompleteException)


def test_short_ascii_sync_error(helper):
    helper.write_file_to_framer("short_ascii_sync_error.ASC")
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, ne.MAX_SHORT_ASCII_MESSAGE_LENGTH, buffer_size=ne.MAX_SHORT_ASCII_MESSAGE_LENGTH)


def test_short_ascii_bad_crc(helper):
    data = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*ffffffff\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, len(data), buffer_size=len(data))


def test_short_ascii_run_on_crc(helper):
    data = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*a5db8c7bff\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.IncompleteException)


def test_short_ascii_inadequate_buffer(helper):
    # "<binary BESTPOS log>"
    data = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*a5db8c7b\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.BufferFullException, len(data) - 1)
    helper.test_framer_manager(DECODE_FORMAT.ASCII, len(data), len(data))


def test_short_ascii_byte_by_byte(helper):
    data = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*a5db8c7b\r\n"
    log_size = len(data)
    remaining_bytes = log_size
    expected_meta_data = oem.MetaData()
    expected_meta_data.format = DECODE_FORMAT.ASCII
    while True:
        helper.write_bytes_to_framer_manager(data[log_size - remaining_bytes:][:1])
        remaining_bytes -= 1
        expected_meta_data.length = log_size - remaining_bytes
        # We have to process the CRC all at the same time, so we can't test byte-by-byte
        # within it
        if remaining_bytes >= oem.OEM4_ASCII_CRC_LENGTH + 2:  # CRC + CRLF
            helper.test_framer_manager_errors(ne.IncompleteException)

        if not remaining_bytes:
            break
    expected_meta_data.length = log_size
    helper.test_framer_manager(DECODE_FORMAT.ASCII, log_size)


def test_short_ascii_segmented(helper):
    data = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*a5db8c7b\r\n"
    bytes_written = 0
    helper.write_bytes_to_framer_manager(data[bytes_written:][:oem.OEM4_SHORT_ASCII_SYNC_LENGTH])
    bytes_written += oem.OEM4_SHORT_ASCII_SYNC_LENGTH
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:26])
    bytes_written += 26
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:82])
    bytes_written += 82
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:1])
    bytes_written += 1
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:oem.OEM4_ASCII_CRC_LENGTH + 2])
    bytes_written += oem.OEM4_ASCII_CRC_LENGTH + 2
    helper.test_framer_manager(DECODE_FORMAT.ASCII, bytes_written)

    assert bytes_written == len(data)


def test_short_ascii_trick(helper):
    data = b"%;*\r\n%%**\r\n%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*a5db8c7b\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 5)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 1)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 5)
    helper.test_framer_manager(DECODE_FORMAT.ASCII, 120)


# -------------------------------------------------------------------------------------------------------
# Short Binary Framer Unit Tests
# -------------------------------------------------------------------------------------------------------
def test_short_binary_complete(helper):
    # "<short binary rawimusx log>"
    data = bytes(
        [0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97,
         0x55, 0xA8, 0x32, 0x94, 0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87, 0xF3, 0xFF,
         0x38, 0xEA, 0xFC, 0xFF, 0x66, 0xB7, 0xFC, 0xFF, 0x1C, 0x5F, 0xFF, 0xFF, 0x59, 0xD9, 0xFF, 0xFF, 0x47, 0x5F,
         0xAF, 0xBA])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.BINARY, len(data))


def test_short_binary_incomplete(helper):
    # "<incomplete short binary rawimusx log>"
    data = bytes(
        [0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97,
         0x55, 0xA8, 0x32, 0x94, 0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.IncompleteException)


def test_short_binary_buffer_full(helper):
    # "<incomplete short binary rawimusx log>"
    data = bytes(
        [0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97,
         0x55, 0xA8, 0x32, 0x94, 0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87])
    helper.write_bytes_to_framer_manager(data)
    expected_meta_data = oem.MetaData()
    expected_meta_data.length = 34
    expected_meta_data.format = DECODE_FORMAT.BINARY
    helper.test_framer_manager_errors(ne.BufferFullException, len(data) - 1)


def test_short_binary_sync_error(helper):
    helper.write_file_to_framer("short_binary_sync_error.BIN")
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, None)


def test_short_binary_bad_crc(helper):
    # "<short binary rawimusx log>"
    data = bytes(
        [0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97,
         0x55, 0xA8, 0x32, 0x94, 0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87, 0xF3, 0xFF,
         0x38, 0xEA, 0xFC, 0xFF, 0x66, 0xB7, 0xFC, 0xFF, 0x1C, 0x5F, 0xFF, 0xFF, 0x59, 0xD9, 0xFF, 0xFF, 0x47, 0x5F,
         0xAF, 0xFF])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, len(data))


def test_short_binary_run_on_crc(helper):
    # "<short binary rawimusx log>FF"
    data = bytes(
        [0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97,
         0x55, 0xA8, 0x32, 0x94, 0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87, 0xF3, 0xFF,
         0x38, 0xEA, 0xFC, 0xFF, 0x66, 0xB7, 0xFC, 0xFF, 0x1C, 0x5F, 0xFF, 0xFF, 0x59, 0xD9, 0xFF, 0xFF, 0x47, 0x5F,
         0xAF, 0xBA, 0xFF, 0xFF])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.BINARY, 56)


def test_short_binary_inadequate_buffer(helper):
    # "<short binary rawimusx log>"
    data = bytes(
        [0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97,
         0x55, 0xA8, 0x32, 0x94, 0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87, 0xF3, 0xFF,
         0x38, 0xEA, 0xFC, 0xFF, 0x66, 0xB7, 0xFC, 0xFF, 0x1C, 0x5F, 0xFF, 0xFF, 0x59, 0xD9, 0xFF, 0xFF, 0x47, 0x5F,
         0xAF, 0xBA])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.BufferFullException, len(data) - 1)
    helper.test_framer_manager(DECODE_FORMAT.BINARY, len(data), len(data))


def test_short_binary_byte_by_byte(helper):
    # "<short binary rawimusx log>"
    data = bytes(
        [0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97,
         0x55, 0xA8, 0x32, 0x94, 0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87, 0xF3, 0xFF,
         0x38, 0xEA, 0xFC, 0xFF, 0x66, 0xB7, 0xFC, 0xFF, 0x1C, 0x5F, 0xFF, 0xFF, 0x59, 0xD9, 0xFF, 0xFF, 0x47, 0x5F,
         0xAF, 0xBA])
    log_size = len(data)
    remaining_bytes = log_size
    expected_meta_data = oem.MetaData()
    expected_meta_data.format = DECODE_FORMAT.UNKNOWN
    while True:
        helper.write_bytes_to_framer_manager(data[log_size - remaining_bytes:][:1])
        remaining_bytes -= 1
        expected_meta_data.length = log_size - remaining_bytes
        if expected_meta_data.length == oem.OEM4_SHORT_BINARY_SYNC_LENGTH:
            expected_meta_data.format = DECODE_FORMAT.BINARY

        if remaining_bytes > 0:
            helper.test_framer_manager_errors(ne.IncompleteException)
        else:
            break
    expected_meta_data.length = log_size
    helper.test_framer_manager(DECODE_FORMAT.BINARY, log_size)


def test_short_binary_segmented(helper):
    # "<short binary rawimusx log>"
    data = bytes(
        [0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97,
         0x55, 0xA8, 0x32, 0x94, 0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87, 0xF3, 0xFF,
         0x38, 0xEA, 0xFC, 0xFF, 0x66, 0xB7, 0xFC, 0xFF, 0x1C, 0x5F, 0xFF, 0xFF, 0x59, 0xD9, 0xFF, 0xFF, 0x47, 0x5F,
         0xAF, 0xBA])
    bytes_written = 0
    helper.write_bytes_to_framer_manager(data[bytes_written:][:oem.OEM4_SHORT_BINARY_SYNC_LENGTH])
    bytes_written += oem.OEM4_SHORT_BINARY_SYNC_LENGTH
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(
        data[bytes_written:][:oem.OEM4_SHORT_BINARY_HEADER_LENGTH - oem.OEM4_SHORT_BINARY_SYNC_LENGTH])
    bytes_written += oem.OEM4_SHORT_BINARY_HEADER_LENGTH - oem.OEM4_SHORT_BINARY_SYNC_LENGTH
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:40])
    bytes_written += 40
    helper.test_framer_manager_errors(ne.IncompleteException)

    helper.write_bytes_to_framer_manager(data[bytes_written:][:oem.OEM4_BINARY_CRC_LENGTH])
    bytes_written += oem.OEM4_BINARY_CRC_LENGTH
    helper.test_framer_manager(DECODE_FORMAT.BINARY, bytes_written)


def test_short_binary_trick(helper):
    # "<short binary sync><short binary sync + part header><short binary sync 1><short binary RAWIMUSX log>"
    data = bytes(
        [0xAA, 0x44, 0x13, 0xAA, 0x44, 0x13, 0x28, 0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xAA, 0xAA, 0x44, 0x13, 0x28,
         0xB6, 0x05, 0x9C, 0x06, 0x78, 0xB9, 0xE2, 0x1C, 0x00, 0x0B, 0x9C, 0x06, 0x0B, 0x97, 0x55, 0xA8, 0x32, 0x94,
         0x1D, 0x41, 0x03, 0x15, 0x80, 0x00, 0xEB, 0xD0, 0x91, 0x02, 0xA6, 0x87, 0xF3, 0xFF, 0x38, 0xEA, 0xFC, 0xFF,
         0x66, 0xB7, 0xFC, 0xFF, 0x1C, 0x5F, 0xFF, 0xFF, 0x59, 0xD9, 0xFF, 0xFF, 0x47, 0x5F, 0xAF, 0xBA, 0xFF, 0xFF,
         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
         0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF])
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 3)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 10)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 1)
    helper.test_framer_manager(DECODE_FORMAT.BINARY, 56)


# -------------------------------------------------------------------------------------------------------
# Abbreviated ASCII Framer Unit Tests
# -------------------------------------------------------------------------------------------------------
def test_abbrev_ascii_complete(helper):
    data = (b"<BESTPOS COM1 0 72.0 FINESTEERING 2215 148248.000 02000020 cdba 32768\r\n"
            b"<     SOL_COMPUTED SINGLE 51.15043711386 -114.03067767000 1097.2099 -17.0000 WGS84 0.9038 0.8534 1.7480 \"\" 0.000 0.000 35 30 30 30 00 06 39 33\r\n[COM1]")
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.ABB_ASCII, len(data) - 6)


def test_abbrev_ascii_incomplete(helper):
    data = (b"<BESTPOS COM1 0 72.0 FINESTEERING 2215 148248.000 02000020 cdba 32768\r\n"
            b"<     SOL_COMPUTED SINGLE 51.15043711386 ")
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.IncompleteException)


def test_abbrev_ascii_buffer_full(helper):
    data = b"<ERROR:Message is invalid for this model\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.BufferFullException, len(data) - 1)


def test_abbrev_ascii_sync_error(helper):
    helper.write_file_to_framer("abbreviated_ascii_sync_error.ASC")
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, ne.MAX_ASCII_MESSAGE_LENGTH, buffer_size=ne.MAX_ASCII_MESSAGE_LENGTH)


def test_abbrev_ascii_inadequate_buffer(helper):
    data = (b"<BESTPOS COM1 0 72.0 FINESTEERING 2215 148248.000 02000020 cdba 32768\r\n"
            b"<     SOL_COMPUTED SINGLE 51.15043711386 -114.03067767000 1097.2099 -17.0000 WGS84 0.9038 0.8534 1.7480 \"\" 0.000 0.000 35 30 30 30 00 06 39 33\r\n[COM1]")
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager_errors(ne.BufferFullException, len(data) - 7)
    helper.test_framer_manager(DECODE_FORMAT.ABB_ASCII, len(data) - 6, len(data) - 6)


def test_abbrev_ascii_no_prompt(helper):
    data = (b"<TIME COM1 0 48.5 FINESTEERING 2211 314480.000 02000000 9924 32768\r\n"
            b"<     VALID -1.055585415e-09 7.492303535e-10 -17.99999999958 2022 5 25 15 21 2000 VALID\r\n"
            b"<TIME COM1 0 46.5 FINESTEERING 2211 314490.000 02000000 9924 32768\r\n"
            b"<     VALID 5.035219694e-10 7.564775104e-10 -17.99999999958 2022 5 25 15 21 12000 VALID\r\n")
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.ABB_ASCII, 157)
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.ABB_ASCII, 157)


def test_abbrev_ascii_multiline(helper):
    data = (b"<SAVEDSURVEYPOSITIONS COM1 0 55.5 FINESTEERING 2211 324085.143 02000000 ddf2 32768\r\n"
            b"<     2 \r\n"
            b"<          \"MN01\" 51.11600000000 -114.03800000000 1065.0000 \r\n"
            b"<          \"MN02\" 51.11400000000 -114.03700000000 1063.1000\r\n[COM1]")
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.ABB_ASCII, len(data) - 6)


def test_abbrev_ascii_response(helper):
    data = b"<ERROR:Message is invalid for this model\r\n"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.ABB_ASCII, len(data), response=True)


def test_abbrev_ascii_swapped(helper):
    data = (b"<     64 60 B1D2 4 e2410e75b821e2664201b02000b022816c36140020001ddde0000000\r\n"
            b"<BDSRAWNAVSUBFRAME ICOM1_29 0 40.5 FINESTEERING 2204 236927.000 02060000 88f3 16807\r\n<GARBAGE")
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 77)
    helper.test_framer_manager(DECODE_FORMAT.UNKNOWN, 85)


def test_abbrev_ascii_empty_array(helper):
    data = b"<RANGE COM1 0 95.5 UNKNOWN 0 170.000 025c0020 5103 16807\r\n<     0 \r\n<         \r\n[COM1]"
    helper.write_bytes_to_framer_manager(data)
    helper.test_framer_manager(DECODE_FORMAT.ABB_ASCII, len(data) - 6)


# -------------------------------------------------------------------------------------------------------
# Framer Manager Interface Unit Tests
# -------------------------------------------------------------------------------------------------------
@pytest.fixture(scope="function")
def oem_legacy_framer_manager():
    return ne.FramerManager(["OEM"])

@pytest.fixture(scope="function")
def oem_framer_manager():
    return ne.FramerManager(["OEM_ASCII", "OEM_ABB_ASCII", "OEM_BINARY", "OEM_ASCII_SHORT", "OEM_BINARY_SHORT"])


def test_oem_framer_manager_active_framer_name(oem_legacy_framer_manager):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    oem_legacy_framer_manager.write(data)
    oem_legacy_framer_manager.get_frame()
    assert oem_legacy_framer_manager.active_framer_name == "OEM"


def test_oem_framer_manager_available_space(oem_framer_manager):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    starting_available_space = oem_framer_manager.available_space
    assert starting_available_space > 0
    oem_framer_manager.write(data)
    assert oem_framer_manager.available_space == starting_available_space - len(data)


def test_oem_framer_manager_flush(oem_framer_manager):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    starting_available_space = oem_framer_manager.available_space
    oem_framer_manager.write(data)
    flushed = oem_framer_manager.flush()
    assert flushed == data
    assert oem_framer_manager.available_space == starting_available_space


FLUSH_FIRST = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
FLUSH_SECOND = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*a5db8c7b\r\n"


def test_oem_framer_manager_flush_length(oem_framer_manager):
    oem_framer_manager.write(FLUSH_FIRST + FLUSH_SECOND)
    starting_available_space = oem_framer_manager.available_space

    assert oem_framer_manager.flush(0) == b""
    assert oem_framer_manager.flush(10) == FLUSH_FIRST[:10]
    assert oem_framer_manager.available_space == starting_available_space + 10
    assert oem_framer_manager.flush(len(FLUSH_FIRST) - 10) == FLUSH_FIRST[10:]
    # A length past the end of the buffer flushes only what is there
    assert oem_framer_manager.flush(2 * len(FLUSH_SECOND)) == FLUSH_SECOND
    with pytest.raises(ne.BufferEmptyException):
        oem_framer_manager.get_frame()


def test_oem_framer_manager_peek_then_flush(oem_framer_manager):
    oem_framer_manager.write(b"xyz" + FLUSH_FIRST + FLUSH_SECOND)
    for expected, expected_format, expected_complete in [(b"xyz", DECODE_FORMAT.UNKNOWN, False),
                                                         (FLUSH_FIRST, DECODE_FORMAT.ASCII, True),
                                                         (FLUSH_SECOND, DECODE_FORMAT.ASCII, True)]:
        frame, meta, known_complete = oem_framer_manager.peek()
        assert (frame, meta.format, known_complete) == (expected, expected_format, expected_complete)
        assert oem_framer_manager.flush(meta.length) == expected
    with pytest.raises(ne.BufferEmptyException):
        oem_framer_manager.peek()


def test_oem_framer_manager_flush_partial_frame(oem_framer_manager):
    # Flushing a frame that get_frame() has partly scanned must not leave stale state behind
    oem_framer_manager.write(FLUSH_FIRST[:50])
    with pytest.raises(ne.IncompleteException):
        oem_framer_manager.get_frame()
    assert oem_framer_manager.flush(50) == FLUSH_FIRST[:50]

    oem_framer_manager.write(FLUSH_SECOND)
    frame, meta = oem_framer_manager.get_frame()
    assert frame == FLUSH_SECOND
    assert meta.format == DECODE_FORMAT.ASCII


def test_oem_framer_manager_flush_without_reporting_unknown_bytes(oem_framer_manager):
    # The bytes are still removed, just not returned
    oem_framer_manager.report_unknown_bytes = False
    oem_framer_manager.write(FLUSH_FIRST)
    assert oem_framer_manager.flush(10) == b""
    oem_framer_manager.report_unknown_bytes = True
    assert oem_framer_manager.flush() == FLUSH_FIRST[10:]


def test_oem_framer_manager_iteration(oem_framer_manager):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    starting_available_space = oem_framer_manager.available_space
    for _ in range(20):
        oem_framer_manager.write(data)

    for frame, meta in oem_framer_manager:
        assert frame == data # Exclude CRLF
        assert meta.format == DECODE_FORMAT.ASCII
        assert meta.length == len(data) # Exclude CRLF

    assert oem_framer_manager.available_space == starting_available_space


def test_no_report_unknown(oem_framer_manager):
    oem_framer_manager.report_unknown_bytes = False
    data = b"xyz"
    oem_framer_manager.write(data)
    frame, meta = oem_framer_manager.get_frame()
    assert frame == b""
    assert meta.format == DECODE_FORMAT.UNKNOWN
    assert meta.length == len(data)


# -------------------------------------------------------------------------------------------------------
# Framer Manager Peek Unit Tests
# -------------------------------------------------------------------------------------------------------
def test_oem_framer_manager_peek_complete(oem_framer_manager):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    starting_available_space = oem_framer_manager.available_space
    oem_framer_manager.write(data)
    for _ in range(2):
        frame, meta, known_complete = oem_framer_manager.peek()
        assert known_complete is True
        assert frame == data
        assert meta.format == DECODE_FORMAT.ASCII
        assert meta.length == len(data)
    assert oem_framer_manager.available_space == starting_available_space - len(data)

    frame, meta = oem_framer_manager.get_frame()
    assert frame == data
    assert meta.format == DECODE_FORMAT.ASCII
    assert oem_framer_manager.available_space == starting_available_space


def test_oem_framer_manager_peek_incomplete(oem_framer_manager):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1"
    oem_framer_manager.write(data)
    for _ in range(2):
        frame, meta, known_complete = oem_framer_manager.peek()
        assert known_complete is False
        assert frame == data
        assert meta.format == DECODE_FORMAT.ASCII
        assert meta.length == len(data)

    with pytest.raises(ne.IncompleteException):
        oem_framer_manager.get_frame()


def test_oem_framer_manager_peek_abbrev_ascii_complete(oem_framer_manager):
    data = (b"<BESTPOS COM1 0 72.0 FINESTEERING 2215 148248.000 02000020 cdba 32768\r\n"
            b"<     SOL_COMPUTED SINGLE 51.15043711386 -114.03067767000 1097.2099 -17.0000 WGS84 0.9038 0.8534 1.7480 \"\" 0.000 0.000 35 30 30 30 00 06 39 33\r\n[COM1]")
    oem_framer_manager.write(data)
    expected_frame = data[:-6]  # Exclude the [COM1] prompt
    for _ in range(2):
        frame, meta, known_complete = oem_framer_manager.peek()
        assert known_complete is True
        assert frame == expected_frame
        assert meta.format == DECODE_FORMAT.ABB_ASCII
        assert meta.length == len(expected_frame)

    frame, meta = oem_framer_manager.get_frame()
    assert frame == expected_frame
    assert meta.format == DECODE_FORMAT.ABB_ASCII


def test_oem_framer_manager_peek_abbrev_ascii_end_of_buffer(oem_framer_manager):
    # An abbreviated ASCII message has no end delimiter, so its end isn't known until the next bytes arrive
    data = (b"<BESTPOS COM1 0 72.0 FINESTEERING 2215 148248.000 02000020 cdba 32768\r\n"
            b"<     SOL_COMPUTED SINGLE 51.15043711386 -114.03067767000 1097.2099 -17.0000 WGS84 0.9038 0.8534 1.7480 \"\" 0.000 0.000 35 30 30 30 00 06 39 33\r\n")
    oem_framer_manager.write(data)
    frame, meta, known_complete = oem_framer_manager.peek()
    assert frame == data
    assert known_complete is False

    oem_framer_manager.write(b"[COM1]")
    frame, meta, known_complete = oem_framer_manager.peek()
    assert frame == data
    assert meta.format == DECODE_FORMAT.ABB_ASCII
    assert known_complete is True


def test_oem_framer_manager_peek_binary_complete(oem_framer_manager):
    # "<binary BESTPOS log>"
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0x89])
    oem_framer_manager.write(data)
    for _ in range(2):
        frame, meta, known_complete = oem_framer_manager.peek()
        assert known_complete is True
        assert frame == data
        assert meta.format == DECODE_FORMAT.BINARY
        assert meta.length == len(data)

    frame, meta = oem_framer_manager.get_frame()
    assert frame == data
    assert meta.format == DECODE_FORMAT.BINARY


def test_oem_framer_manager_peek_binary_incomplete(oem_framer_manager):
    # "<incomplete binary BESTPOS log>", first 40 bytes only
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00])
    oem_framer_manager.write(data)
    for _ in range(2):
        frame, meta, known_complete = oem_framer_manager.peek()
        assert known_complete is False
        assert frame == data
        assert meta.format == DECODE_FORMAT.BINARY
        assert meta.length == len(data)

    with pytest.raises(ne.IncompleteException):
        oem_framer_manager.get_frame()


def test_oem_framer_manager_peek_unknown(oem_framer_manager):
    data = b"xyz"
    oem_framer_manager.write(data)
    for _ in range(2):
        frame, meta, known_complete = oem_framer_manager.peek()
        assert known_complete is False
        assert frame == data
        assert meta.format == DECODE_FORMAT.UNKNOWN
        assert meta.length == len(data)

    frame, meta = oem_framer_manager.get_frame()
    assert frame == data
    assert meta.format == DECODE_FORMAT.UNKNOWN


def test_oem_framer_manager_peek_buffer_full(oem_framer_manager):
    data = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    oem_framer_manager.write(data)
    with pytest.raises(ne.BufferFullException):
        oem_framer_manager.peek(len(data) - 1)

    # The frame must still be in the buffer after a failed peek
    frame, meta, known_complete = oem_framer_manager.peek(len(data))
    assert known_complete is True
    assert frame == data
    assert meta.format == DECODE_FORMAT.ASCII


def test_oem_framer_manager_peek_empty(oem_framer_manager):
    with pytest.raises(ne.BufferEmptyException):
        oem_framer_manager.peek()


def test_oem_framer_manager_peek_then_get_frame(oem_framer_manager):
    first = b"#BESTPOSA,COM1,0,83.5,FINESTEERING,2163,329760.000,02400000,b1f6,65535;SOL_COMPUTED,SINGLE,51.15043874397,-114.03066788586,1097.6822,-17.0000,WGS84,1.3648,1.1806,3.1112,\"\",0.000,0.000,18,18,18,0,00,02,11,01*c3194e35\r\n"
    second = b"%RAWIMUSXA,1692,484620.664;00,11,1692,484620.664389000,00801503,43110635,-817242,-202184,-215194,-41188,-9895*a5db8c7b\r\n"
    oem_framer_manager.write(first + second)

    frame, meta, known_complete = oem_framer_manager.peek()
    assert known_complete is True
    assert frame == first
    assert meta.format == DECODE_FORMAT.ASCII

    frame, meta = oem_framer_manager.get_frame()
    assert frame == first

    # Peeking after a consumed frame sees the next frame
    frame, meta, known_complete = oem_framer_manager.peek()
    assert known_complete is True
    assert frame == second
    assert meta.format == DECODE_FORMAT.ASCII

    frame, meta = oem_framer_manager.get_frame()
    assert frame == second
    assert meta.format == DECODE_FORMAT.ASCII


def test_framer_manager_peek_does_not_reorder_framers():
    # "<binary BESTPOS log>" is matched by OEM_BINARY, which is not the first framer in the registry
    data = bytes(
        [0xAA, 0x44, 0x12, 0x1C, 0x2A, 0x00, 0x00, 0x20, 0x48, 0x00, 0x00, 0x00, 0xA3, 0xB4, 0x73, 0x08, 0x98, 0x74,
         0xA8, 0x13, 0x00, 0x00, 0x00, 0x02, 0xF6, 0xB1, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
         0xFC, 0xAB, 0xE1, 0x82, 0x41, 0x93, 0x49, 0x40, 0xBA, 0x32, 0x86, 0x8A, 0xF6, 0x81, 0x5C, 0xC0, 0x00, 0x10,
         0xE5, 0xDF, 0x71, 0x23, 0x91, 0x40, 0x00, 0x00, 0x88, 0xC1, 0x3D, 0x00, 0x00, 0x00, 0x24, 0x21, 0xA5, 0x3F,
         0xF1, 0x8F, 0x8F, 0x3F, 0x43, 0x74, 0x3C, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x15, 0x15, 0x15, 0x00, 0x00, 0x02, 0x11, 0x01, 0x55, 0xCE, 0xC3, 0x89])
    framer_manager = ne.FramerManager(["OEM_ASCII", "OEM_BINARY"])
    framer_manager.write(data)

    frame, meta, known_complete = framer_manager.peek()
    assert known_complete is True
    assert frame == data
    assert meta.format == DECODE_FORMAT.BINARY
    assert framer_manager.active_framer_name == "OEM_ASCII"

    # Consuming the frame still moves the framer that found it to the front
    frame, meta = framer_manager.get_frame()
    assert frame == data
    assert framer_manager.active_framer_name == "OEM_BINARY"
