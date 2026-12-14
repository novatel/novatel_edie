"""Smoke tests for in-Python construction and mutation of real OEM messages.

Scope:
 - Message construction with optional header + scalar/enum/string kwargs
 - setattr on SIMPLE and ENUM fields after construction
 - STRING field setter on real messages (CONFIGCODE, SETNAV)
 - Encode/decode round-trip after Python-side mutation
 - Variable-length array setter on a real message (PASSCOM1)
 - Array-specific validation on a real message (RANGE)
 - Short vs. standard header selection on encode (RAWIMUSX, BESTPOS)
 - General validation (unknown kwarg / unknown setattr / type mismatch) on
   a real message (BESTPOS)
 - Runtime verification of each database-backed bitmask field on real OEM
     message instances.
"""

import pytest

import novatel_edie as ne
import novatel_edie.oem as oem
from novatel_edie import ENCODE_FORMAT

from novatel_edie.oem.messages import (
    BESTPOS,
    BESTPOS_B1F6,
    BESTPOS_CDBA,
    BESTSATS,
    BESTSATS_satellite_entries_Field,
    ChannelTrackingStatus,
    ExtendedSolutionStatus,
    LOG,
    LOGLIST,
    LOGLIST_log_list_Field,
    MessageId,
    PASSCOM1,
    RANGE,
    RANGE_obs_Field,
    SignalMask,
    SOFTLOADDATA,
    TRACKSTAT,
    TRACKSTAT_chan_status_Field,
)
from novatel_edie.oem.enums import (
    ChannelCorrelatorType,
    ChannelTrackingState,
    Datum,
    MessageFormat,
    PseudorangeInnoCorrection,
    SatelliteSystem,
    SolStatus,
    SolType,
)
from novatel_edie.oem.messages import BESTPOS, BESTPOS_B1F6, RANGE, PASSCOM1, RANGE_obs_Field, CONFIGCODE, SETNAV, RAWIMUSX
from novatel_edie.oem.enums import SolStatus, SolType, Datum, Security

class TestMessageConstruction:
    """Construct real OEM messages from scratch with kwargs."""

    def test_scalar_kwargs_only(self):
        m = BESTPOS_B1F6(latitude=45.5, longitude=-122.3)
        assert m.latitude == 45.5
        assert m.longitude == -122.3
        # __init__ overrides these two header fields from the message definition,
        # regardless of what the caller passed.
        assert m.header.message_id == 42  # BESTPOS logID
        assert m.header.message_definition_crc == 0xB1F6

    def test_with_header_and_scalar_kwargs(self):
        h = oem.Header(week=2300, milliseconds=345600.0)
        m = BESTPOS(header=h, latitude=99.0)
        # Caller-supplied header fields survive.
        assert m.header.week == 2300
        assert m.header.milliseconds == 345600.0
        # Field value applied.
        assert m.latitude == 99.0
        # Two header fields are always overridden by __init__.
        assert m.header.message_id == 42
        assert m.header.message_definition_crc != 0

    def test_bestpos_full(self):
        # Act
        m = BESTPOS(
            header=None,
            solution_status=SolStatus.COLD_START,
            position_type=SolType.FIXEDPOS,
            latitude=12.1,
            longitude=32.3,
            orthometric_height=12,
            undulation=10,
            datum_id=Datum.WGS84,
            latitude_std_dev=1.5,
            longitude_std_dev=1.5,
            height_std_dev=2.0,
            base_id='AB12',
            diff_age=3.0,
            solution_age=4.0,
            num_svs=12,
            num_soln_svs=10,
            num_soln_L1_svs=8,
            num_soln_multi_svs=6,
            extended_solution_status2=0,
            ext_sol_stat=0,
            gal_and_bds_mask=0,
            gps_and_glo_mask=0
        )
        # Assert
        assert m.solution_status == SolStatus.COLD_START
        assert m.position_type == SolType.FIXEDPOS
        assert m.latitude == 12.1
        assert m.longitude == 32.3
        assert m.orthometric_height == 12
        assert m.undulation == 10
        assert m.datum_id == Datum.WGS84
        assert m.latitude_std_dev == 1.5
        assert m.longitude_std_dev == 1.5
        assert m.height_std_dev == 2.0
        assert m.base_id == 'AB12'
        assert m.diff_age == 3.0
        assert m.solution_age == 4.0
        assert m.num_svs == 12
        assert m.num_soln_svs == 10
        assert m.num_soln_L1_svs == 8
        assert m.num_soln_multi_svs == 6
        assert m.extended_solution_status2 == 0
        assert m.ext_sol_stat == 0
        assert m.gal_and_bds_mask == 0
        assert m.gps_and_glo_mask == 0


@pytest.mark.parametrize('constructor_type', ['value', 'components'])
class TestBitfields:
    """Bitfield values on concrete OEM message instances."""

    def test_bestpos_ext_sol_stat(self, constructor_type):
        # Arrange
        expected_value = 0b0011011
        bitfield_params = {
            'rtk_solution_verified': 1,
            'pseudorange_inno_correction': PseudorangeInnoCorrection.NOVATEL_BLENDED_IONO_VALUE,
            'rtk_assist_active': 1,
            'antenna_information_missing': 0,
        }

        # Act
        if constructor_type == 'value':
            bitfield = ExtendedSolutionStatus(expected_value)
        else:
            bitfield = ExtendedSolutionStatus(**bitfield_params)
        message = BESTPOS(
            ext_sol_stat=bitfield
        )

        # Assert
        assert message.ext_sol_stat.value == expected_value
        assert message.ext_sol_stat.antenna_information_missing == 0
        assert message.ext_sol_stat.pseudorange_inno_correction == PseudorangeInnoCorrection.NOVATEL_BLENDED_IONO_VALUE
        assert isinstance(message.ext_sol_stat.pseudorange_inno_correction, PseudorangeInnoCorrection)
        assert message.ext_sol_stat.rtk_assist_active == 1
        assert message.ext_sol_stat.rtk_solution_verified == 1
        assert message.ext_sol_stat.terrain_compensation_applied == 0

    def test_bestpos_cdba_ext_sol_stat(self, constructor_type):
        # Arrange
        expected_value = 0b0100101
        bitfield_params = {
            'rtk_solution_verified': 1,
            'pseudorange_inno_correction': PseudorangeInnoCorrection.SBAS_BROADCAST,
            'rtk_assist_active': 0,
            'antenna_information_missing': 1,
        }

        # Act
        if constructor_type == 'value':
            bitfield = ExtendedSolutionStatus(expected_value)
        else:
            bitfield = ExtendedSolutionStatus(**bitfield_params)
        message = BESTPOS_CDBA(
            ext_sol_stat=bitfield,
        )

        # Assert
        assert message.ext_sol_stat.value == expected_value
        assert message.ext_sol_stat.antenna_information_missing == 1
        assert message.ext_sol_stat.pseudorange_inno_correction == PseudorangeInnoCorrection.SBAS_BROADCAST
        assert message.ext_sol_stat.rtk_assist_active == 0
        assert message.ext_sol_stat.rtk_solution_verified == 1
        assert message.ext_sol_stat.terrain_compensation_applied == 0

    def test_bestsats_status_mask(self, constructor_type):
        # Arrange
        expected_value = 0b101
        bitfield_params = {
            'gps_l1_used': 1,
            'gps_l5_used': 1,
        }

        # Act
        if constructor_type == 'value':
            bitfield = SignalMask(expected_value)
        else:
            bitfield = SignalMask(**bitfield_params)
        entry = BESTSATS_satellite_entries_Field(status_mask=bitfield)

        message = BESTSATS(satellite_entries=[entry])
        status_mask = message.satellite_entries[0].status_mask

        # Assert
        assert status_mask.value == expected_value
        assert status_mask.gps_l1_used == 1
        assert status_mask.gps_l2_used == 0
        assert status_mask.gps_l5_used == 1

    def test_range_c_status(self, constructor_type):
        # Arrange
        expected_value = 0x12009
        bitfield_params = {
            'tracking_state': ChannelTrackingState.CHANNEL_ALIGNMENT,
            'correlator_type': ChannelCorrelatorType.STANDARD,
            'satellite_system': SatelliteSystem.GLONASS,
        }

        # Act
        if constructor_type == 'value':
            bitfield = ChannelTrackingStatus(expected_value)
        else:
            bitfield = ChannelTrackingStatus(**bitfield_params)
        observation = RANGE_obs_Field(c_status=bitfield)

        message = RANGE(obs=[observation])
        c_status = message.obs[0].c_status

        # Assert
        assert c_status.value == expected_value
        assert c_status.tracking_state == ChannelTrackingState.CHANNEL_ALIGNMENT
        assert c_status.correlator_type == ChannelCorrelatorType.STANDARD
        assert c_status.satellite_system == SatelliteSystem.GLONASS
        assert isinstance(c_status.tracking_state, ChannelTrackingState)
        assert isinstance(c_status.correlator_type, ChannelCorrelatorType)
        assert isinstance(c_status.satellite_system, SatelliteSystem)

    def test_trackstat_channel_status(self, constructor_type):
        # Arrange
        expected_value = 0x12009
        bitfield_params = {
            'tracking_state': ChannelTrackingState.CHANNEL_ALIGNMENT,
            'correlator_type': ChannelCorrelatorType.STANDARD,
            'satellite_system': SatelliteSystem.GLONASS,
        }

        # Act
        if constructor_type == 'value':
            bitfield = ChannelTrackingStatus(expected_value)
        else:
            bitfield = ChannelTrackingStatus(**bitfield_params)
        channel = TRACKSTAT_chan_status_Field(channel_status=bitfield)

        message = TRACKSTAT(chan_status=[channel])
        channel_status = message.chan_status[0].channel_status

        # Assert
        assert channel_status.value == expected_value
        assert channel_status.tracking_state == ChannelTrackingState.CHANNEL_ALIGNMENT
        assert channel_status.correlator_type == ChannelCorrelatorType.STANDARD
        assert channel_status.satellite_system == SatelliteSystem.GLONASS
        assert isinstance(channel_status.tracking_state, ChannelTrackingState)
        assert isinstance(channel_status.correlator_type, ChannelCorrelatorType)
        assert isinstance(channel_status.satellite_system, SatelliteSystem)

    def test_loglist_message_id(self, constructor_type):
        # Arrange
        expected_value = 0x400602
        bitfield_params = {
            'message_id': 1538,
            'format': MessageFormat.ABBREVIATED_ASCII,
        }

        # Act
        if constructor_type == 'value':
            bitfield = MessageId(expected_value)
        else:
            bitfield = MessageId(**bitfield_params)
        entry = LOGLIST_log_list_Field(message_id=bitfield)

        message = LOGLIST(log_list=[entry])
        message_id = message.log_list[0].message_id

        # Assert
        assert message_id.value == expected_value
        assert message_id.message_id == 1538
        assert message_id.sibling_id == 0
        assert message_id.format == MessageFormat.ABBREVIATED_ASCII
        assert isinstance(message_id.format, MessageFormat)
        assert message_id.is_response == 0

    def test_log_message_id(self, constructor_type):
        # Arrange
        expected_value = 0xA1002A
        bitfield_params = {
            'message_id': 42,
            'sibling_id': 1,
            'format': MessageFormat.ASCII,
            'is_response': 1,
        }

        # Act
        if constructor_type == 'value':
            bitfield = MessageId(expected_value)
        else:
            bitfield = MessageId(**bitfield_params)
        message = LOG(message_id=bitfield)

        # Assert
        assert message.message_id.value == expected_value
        assert message.message_id.message_id == 42
        assert message.message_id.sibling_id == 1
        assert message.message_id.format == MessageFormat.ASCII
        assert message.message_id.is_response == 1


class TestSetattr:
    """Assign fields on real messages after construction."""

    def test_simple_field(self):
        m = BESTPOS()
        m.latitude = 12.34
        m.longitude = -56.78
        assert m.latitude == 12.34
        assert m.longitude == -56.78

    def test_enum_field(self):
        m = BESTPOS()
        m.solution_status = 3  # SolStatus.SOL_COMPUTED
        assert m.solution_status == SolStatus.SINGULARITY


class TestRoundTrip:
    """Verify Python-side mutations survive encode + decode."""

    def test_setattr_then_encode_then_decode(self, decoders_test_resources):
        # Build a message in Python, encode it, decode it back, confirm the field
        # we set survived the trip.
        m = BESTPOS(latitude=49.123, longitude=-123.456, orthometric_height=42.5)
        encoded = m.encode(ENCODE_FORMAT.ASCII)
        raw = bytes(encoded.message)
        parser = oem.Parser()
        parser.write(raw)
        parsed = parser.read()
        assert isinstance(parsed, BESTPOS)
        assert parsed is not None
        assert parsed.latitude == pytest.approx(49.123, abs=1e-6)
        assert parsed.longitude == pytest.approx(-123.456, abs=1e-6)
        assert parsed.orthometric_height == pytest.approx(42.5, abs=1e-6)

    def test_binary_header_length_matches_encoded_data(self):
        """Ensures that header length gets set correctly on constructed then encoded messages."""
        CRC_LENGTH = 4
        m = BESTPOS(latitude=49.123, longitude=-123.456, orthometric_height=42.5)
        encoded = m.encode(ENCODE_FORMAT.BINARY)
        raw = bytes(encoded.message)

        parser = oem.Parser()
        parser.write(raw)
        parsed = parser.read()
        assert isinstance(parsed, BESTPOS)

        header_length = len(bytes(encoded.header))
        assert parsed.header.length == len(raw) - header_length - CRC_LENGTH
        assert len(raw) == header_length + parsed.header.length + CRC_LENGTH


class TestStringField:
    """STRING field setter on real messages (CONFIGCODE, SETNAV).

    Separate from TestVariableLengthArray because PASSCOM1.buffer and
    BESTPOS.base_id are array fields, while these are FIELD_TYPE.STRING.
    """

    def test_string_kwargs(self):
        m = CONFIGCODE(
            config_state=Security.ERASE_TABLE,
            data1='WJ4HDW',
            description='TABLECLEAR',
        )
        assert m.config_state == Security.ERASE_TABLE
        assert m.data1 == 'WJ4HDW'
        assert m.description == 'TABLECLEAR'

    def test_set_string_field(self):
        m = CONFIGCODE()
        m.data1 = 'ABCDEFGHIJKLMNO'
        assert m.data1 == 'ABCDEFGHIJKLMNO'

    def test_set_multiple_string_fields(self):
        m = CONFIGCODE()
        m.data1 = 'AAAAAAAAAA'
        m.data2 = 'BBBBBBBBBB'
        m.data3 = 'CCCCCCCCCC'
        assert [m.data1, m.data2, m.data3] == ['AAAAAAAAAA', 'BBBBBBBBBB', 'CCCCCCCCCC']

    def test_setnav_full(self):
        # Act
        m = SETNAV(
            from_latitude=11.0,
            from_longitude=22.0,
            to_latitude=33.0,
            to_longitude=44.0,
            track_offset=55.0,
            from_point='ALPHA',
            to_point='BRAVO',
        )
        # Assert
        assert m.from_latitude == 11.0
        assert m.from_longitude == 22.0
        assert m.to_latitude == 33.0
        assert m.to_longitude == 44.0
        assert m.track_offset == 55.0
        assert m.from_point == 'ALPHA'
        assert m.to_point == 'BRAVO'

    @pytest.mark.parametrize('fmt', [
        pytest.param(ENCODE_FORMAT.ASCII, id='ascii'),
        pytest.param(ENCODE_FORMAT.BINARY, id='binary'),
        ])
    def test_string_round_trip(self, fmt):
        # Arrange
        m = CONFIGCODE(
            config_state=Security.ERASE_TABLE,
            data1='WJ4HDW',
            data2='GM5Z99',
            description='TABLECLEAR',
        )
        # Act
        parser = oem.Parser()
        parser.write(bytes(m.encode(fmt).message))
        parsed = parser.read()
        # Assert
        assert isinstance(parsed, CONFIGCODE)
        assert parsed.data1 == 'WJ4HDW'
        assert parsed.data2 == 'GM5Z99'
        assert parsed.description == 'TABLECLEAR'

class TestHeaderTypeOnEncode:
    """Short vs. standard header selection when encoding a message built in Python.

    A message constructed in Python was never decoded from raw bytes, so nothing
    records the shape of an original header; the encoder takes the header type from
    the message definition in the database. RAWIMUSX is declared SHORT there,
    BESTPOS is STANDARD.
    """

    WEEK = 2300
    MILLISECONDS = 345600.0
    RAWIMUSX_MESSAGE_ID = 1462

    @pytest.fixture
    def short_header_message(self) -> RAWIMUSX:
        """A RAWIMUSX with a header timestamp, so the short header's week/ms are observable."""
        return RAWIMUSX(
            header=oem.Header(week=self.WEEK, milliseconds=self.MILLISECONDS),
            gps_week=self.WEEK,
            gps_seconds=self.MILLISECONDS / 1000.0,
        )

    @pytest.mark.parametrize('message_type,expected_length', [
        pytest.param(RAWIMUSX, oem.OEM4_SHORT_BINARY_HEADER_LENGTH, id='short'),
        pytest.param(BESTPOS, oem.OEM4_BINARY_HEADER_LENGTH, id='standard'),
    ])
    def test_binary_header_length(self, message_type: type, expected_length: int):
        # Act
        encoded = message_type().encode(ENCODE_FORMAT.BINARY)
        # Assert
        assert len(bytes(encoded.header)) == expected_length

    def test_binary_header_is_short(self, short_header_message: RAWIMUSX):
        # Act
        encoded = short_header_message.encode(ENCODE_FORMAT.BINARY)
        raw_header = bytes(encoded.header)
        # Assert
        assert len(raw_header) == oem.OEM4_SHORT_BINARY_HEADER_LENGTH
        header = oem.Oem4BinaryShortHeader(raw_header)
        assert header.sync1 == oem.OEM4_BINARY_SYNC1
        assert header.sync2 == oem.OEM4_BINARY_SYNC2
        # Short binary is distinguished from standard binary by its third sync byte.
        assert header.sync3 == oem.OEM4_BINARY_SYNC3 + 1
        assert header.message_id == self.RAWIMUSX_MESSAGE_ID
        assert header.week_no == self.WEEK
        assert header.week_msec == self.MILLISECONDS
        # The short header carries no port, sequence, idle time, status, or CRC fields.
        assert header.length == len(bytes(encoded.message)) - oem.OEM4_SHORT_BINARY_HEADER_LENGTH - oem.OEM4_BINARY_CRC_LENGTH

    def test_ascii_header_is_short(self, short_header_message: RAWIMUSX):
        # Act
        encoded = short_header_message.encode(ENCODE_FORMAT.ASCII)
        # Assert
        # Short ASCII syncs on '%' and carries only the name, week, and seconds.
        assert bytes(encoded.header) == b'%RAWIMUSXA,2300,345.600;'

    def test_short_binary_header_round_trips(self, short_header_message: RAWIMUSX):
        # Act
        parser = oem.Parser()
        parser.write(short_header_message.encode(ENCODE_FORMAT.BINARY).message)
        parsed = parser.read()
        # Assert
        assert isinstance(parsed, RAWIMUSX)
        assert parsed.header.week == self.WEEK
        assert parsed.header.milliseconds == self.MILLISECONDS
        assert parsed.gps_week == self.WEEK
        assert parsed.gps_seconds == pytest.approx(self.MILLISECONDS / 1000.0)


class TestVariableLengthArray:
    """Variable-length array setter on PASSCOM1 and SOFTLOADDATA."""

    @pytest.mark.parametrize('value,exp_value', [
        pytest.param(
            '#BESTPOSA,COM3,0,80.0,FINESTEERING,1337,400920.000,02000000,4ca6,1899;SOL_COMPUT',
            list(b'#BESTPOSA,COM3,0,80.0,FINESTEERING,1337,400920.000,02000000,4ca6,1899;SOL_COMPUT'),
            id='partial_bestpos')
        ])
    def test_set_variable_length_array(self, value, exp_value):
        # Arrange
        m = PASSCOM1()
        # Act
        m.buffer = value
        # Assert
        assert m.buffer == exp_value

    @pytest.mark.parametrize('value', [
        pytest.param(b'A\x00B', id='embedded-nul'),
        pytest.param(bytes(4096), id='all-zero'),
        pytest.param(b'A' * 10 + b'\x00' + b'B' * 4085, id='max-len-embedded-nul'),
    ])
    def test_set_bytes_with_nul(self, value):
        # Act
        m = SOFTLOADDATA(offset=0, data=value)
        # Assert
        assert m.data == list(value)
        # A 28-byte header, 4-byte offset, 4-byte count, the data, then a 4-byte CRC
        assert len(m.encode(ENCODE_FORMAT.BINARY).message) == 28 + 4 + 4 + len(value) + 4

    def test_set_bytearray_data(self):
        # Arrange
        m = SOFTLOADDATA(offset=0)
        value = bytearray(b'A\x00B')
        # Act
        m.data = value
        # Assert
        assert m.data == list(value)

    def test_set_memoryview_data(self):
        # Arrange
        m = SOFTLOADDATA(offset=0)
        value = memoryview(b'A\x00B')
        # Act
        m.data = value
        # Assert
        assert m.data == list(value)


class TestFieldArray:
    """FieldArray setter on a real message (RANGE)."""

    @pytest.fixture
    def decoded_range(self) -> RANGE:
        """A decoded RANGE, whose obs records are stored as contiguous raw bytes."""
        r = RANGE(obs=[RANGE_obs_Field(sv_prn=prn) for prn in (1, 2, 3)])
        parser = oem.Parser()
        parser.write(r.encode(ENCODE_FORMAT.BINARY).message)
        return parser.read()

    def test_set_flat_field_array_element_from_same_array(self, decoded_range: RANGE):
        decoded_range.obs[0] = decoded_range.obs[2]
        assert [obs.sv_prn for obs in decoded_range.obs] == [3, 2, 3]

    def test_build_field_array_from_flat_elements(self, decoded_range: RANGE):
        obs = ne.FieldArray([decoded_range.obs[2], decoded_range.obs[0]])
        assert [o.sv_prn for o in obs] == [3, 1]

    def test_set_field_array(self):
        r = RANGE()
        # Arrange
        r.obs = [
            RANGE_obs_Field(sv_prn=1, psr=1000.0, adr=2000.0, dop=10.0, C_No=30.0),
            RANGE_obs_Field(sv_prn=2, psr=1100.0, adr=2100.0, dop=11.0, C_No=31.0),
            RANGE_obs_Field(sv_prn=3, psr=1200.0, adr=2200.0, dop=12.0, C_No=32.0)
        ]
        # Assert
        assert len(r.obs) == 3
        assert r.obs[0].sv_prn == 1
        assert r.obs[1].psr == pytest.approx(1100.0)
        assert r.obs[2].C_No == pytest.approx(32.0)

    def test_get_flat_field_array(self):
        r = RANGE()
        # Arrange
        r.obs = [
            RANGE_obs_Field(sv_prn=1, psr=1000.0, adr=2000.0, dop=10.0, C_No=30.0),
            RANGE_obs_Field(sv_prn=2, psr=1100.0, adr=2100.0, dop=11.0, C_No=31.0),
            RANGE_obs_Field(sv_prn=3, psr=1200.0, adr=2200.0, dop=12.0, C_No=32.0)
        ]
        # Act
        parser = oem.Parser()
        parser.write(r.encode(ENCODE_FORMAT.BINARY).message)
        msg = parser.read()
        # Assert
        assert isinstance(msg, RANGE)
        assert len(msg.obs) == 3
        assert msg.obs[0].sv_prn == 1
        assert msg.obs[1].psr == pytest.approx(1100.0)
        assert msg.obs[2].C_No == pytest.approx(32.0)

    def test_set_flat_field_array_element(self):
        r = RANGE()
        # Arrange
        r.obs = [
            RANGE_obs_Field(sv_prn=1, psr=1000.0, adr=2000.0, dop=10.0, C_No=30.0),
            RANGE_obs_Field(sv_prn=2, psr=1100.0, adr=2100.0, dop=11.0, C_No=31.0),
            RANGE_obs_Field(sv_prn=3, psr=1200.0, adr=2200.0, dop=12.0, C_No=32.0)
        ]
        # Act
        parser = oem.Parser()
        parser.write(r.encode(ENCODE_FORMAT.BINARY).message)
        msg = parser.read() # RANGE.obs uses contiguous fixed-field storage
        old_field = msg.obs[1]
        msg.obs[1] = RANGE_obs_Field(sv_prn=4, psr=1300.0, adr=2300.0, dop=13.0, C_No=33.0)
        # Assert
        assert isinstance(msg, RANGE)
        assert len(msg.obs) == 3
        assert msg.obs[1].sv_prn == 4
        assert msg.obs[1].psr == pytest.approx(1300.0)
        assert msg.obs[1].adr == pytest.approx(2300.0)
        assert msg.obs[1].dop == pytest.approx(13.0)
        assert msg.obs[1].C_No == pytest.approx(33.0)
        assert old_field.sv_prn == 2
        assert old_field.psr == pytest.approx(1100.0)
        assert old_field.adr == pytest.approx(2100.0)
        assert old_field.dop == pytest.approx(11.0)
        assert old_field.C_No == pytest.approx(31.0)


class TestArrayValidation:
    """Array/length-field rejections on a real message (RANGE)."""

    def test_field_array_setattr_rejected(self):
        r = RANGE()
        with pytest.raises(TypeError, match='FieldArray'):
            r.obs = [1, 2, 3]

    def test_length_field_write_rejected(self):
        r = RANGE()
        with pytest.raises(AttributeError, match='Length cannot be set directly'):
            r.obs_length = 5


class TestGeneralValidation:
    """Message-shape-agnostic rejections on a real message (BESTPOS)."""

    def test_unknown_kwarg_rejected(self):
        with pytest.raises(AttributeError, match='this_is_not_a_field'):
            BESTPOS(this_is_not_a_field=1)

    def test_unknown_setattr_rejected(self):
        m = BESTPOS()
        with pytest.raises(AttributeError, match='does_not_exist'):
            m.does_not_exist = 1

    def test_setattr_type_mismatch_raises(self):
        m = BESTPOS()
        with pytest.raises(TypeError):
            m.latitude = 'not a number'
