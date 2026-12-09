################################################################################
#
# COPYRIGHT NovAtel Inc, 2022. All rights reserved.
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.
#
################################################################################
#                            DESCRIPTION
#
# \file novateltest.hpp
# \brief Unit tests focused on the intermediate format attained via decoding.
################################################################################

import pytest

import novatel_edie as ne
import novatel_edie.oem as oem

@pytest.fixture
def decoder():
    """Fixture for creating a decoder instance."""
    return oem.Decoder()

def nest_values(message: ne.Field):
    """Convert the values of field into a nested list structure.

    Args:
        message: A message or field to retrieve values from.
    Returns:
        list: A nested list of simple values.
    """
    values = message.get_field_values()
    for i, value in enumerate(values):
        if isinstance(value, ne.Field):
            values[i] = nest_values(value)
        elif isinstance(value, (list, ne.FieldArray)):
            list_values = []
            for item in value:
                if isinstance(item, ne.Field):
                    list_values.append(nest_values(item))
                else:
                    list_values.append(item)
            values[i] = list_values

    return values

def compare_with_floating_point(item1, item2) -> bool:
    """Compare items for equality, allowing for floating point tolerance within lists.

    Args:
        item1: The first item to compare.
        item2: The second item to compare.

    Returns:
        bool: True if items are equal or within floating point tolerance, False otherwise.
    """
    if isinstance(item1, list) and isinstance(item2, list):
        if len(item1) != len(item2):
            return False
        for item1, item2 in zip(item1, item2):
            if not compare_with_floating_point(item1, item2):
                return False
        return True
    elif isinstance(item1, dict) and isinstance(item2, dict):
        if item1.keys() != item2.keys():
            return False
        for key in item1.keys():
            if not compare_with_floating_point(item1[key], item2[key]):
                return False
        return True
    elif isinstance(item1, float) and isinstance(item2, float):
        # Compare floating point numbers with a tolerance
        ret_val = abs(item1 - item2) < 1e-3
        return ret_val
    return item1 == item2


@pytest.mark.parametrize("data, exp_type, exp_fields, exp_values", [
    pytest.param(
        b"#BESTPOSA,COM1,0,60.5,FINESTEERING,2166,327153.000,02000000,b1f6,16248;SOL_COMPUTED,WAAS,51.15043699323,-114.03067932462,1096.9772,-17.0000,WGS84,0.6074,0.5792,0.9564,\"131\",7.000,0.000,42,34,34,28,00,0b,1f,37*47bbdc4f\r\n",
        oem.messages.BESTPOS_B1F6, # Does not use most recent CRC
        [
            'solution_status', 'position_type', 'latitude', 'longitude', 'height', 'undulation',
            'datum_id', 'latitude_std_dev', 'longitude_std_dev', 'height_std_dev', 'base_id',
            'diff_age','solution_age', 'num_svs', 'num_soln_svs', 'num_soln_L1_svs',
            'num_soln_multi_svs', 'measurement_source', 'ext_sol_stat', 'gal_and_bds_mask',
            'gps_and_glo_mask'
        ],
        [
            oem.enums.SolStatus.SOL_COMPUTED,
            oem.enums.SolType.WAAS,
            51.15043699323,
            -114.03067932462,
            1096.9772,
            -17.0,
            oem.enums.Datum.WGS84,
            0.6074000000953674,
            0.579200029373169,
            0.9563999772071838,
            '131',
            7.0,
            0.0,
            42,
            34,
            34,
            28,
            0,
            11,
            31,
            55
        ],
        id="BESTPOS"
    ),
    pytest.param(
        b"#BESTPOSA,COM1,0,60.5,FINESTEERING,2166,327153.000,02000000,b1f6,16248;UNRECOGNIZABLE,WAAS,51.15043699323,-114.03067932462,1096.9772,-17.0000,WGS84,0.6074,0.5792,0.9564,\"131\",7.000,0.000,42,34,34,28,00,0b,1f,37*47bbdc4f\r\n",
        oem.messages.BESTPOS_B1F6,
        [
            'solution_status', 'position_type', 'latitude', 'longitude', 'height', 'undulation',
            'datum_id', 'latitude_std_dev', 'longitude_std_dev', 'height_std_dev', 'base_id',
            'diff_age','solution_age', 'num_svs', 'num_soln_svs', 'num_soln_L1_svs',
            'num_soln_multi_svs', 'measurement_source', 'ext_sol_stat', 'gal_and_bds_mask',
            'gps_and_glo_mask'
        ],
        [
            oem.enums.SolStatus.EDIE_UNKNOWN,
            oem.enums.SolType.WAAS,
            51.15043699323,
            -114.03067932462,
            1096.9772,
            -17.0,
            oem.enums.Datum.WGS84,
            0.6074000000953674,
            0.579200029373169,
            0.9563999772071838,
            '131',
            7.0,
            0.0,
            42,
            34,
            34,
            28,
            0,
            11,
            31,
            55
        ],
        id="BESTPOS Unknown Enum"
    ),
    pytest.param(
        b'\xaaD\x12\x1c*\x00\x00 H\x00\x00\x00y\xb4v\x08h\xf5\x7f\x13\x00\x00\x00\x02\xf6\xb1x?\x24\x00\x00\x00\x12\x00\x00\x00\x06\x04\xf7\x84A\x93I@\x00\xfai\xa6\xf6\x81\\\xc0\x9b\xe6\x1d\xa7\xe8#\x91@\x00\x00\x88\xc1=\x00\x00\x00\x91~\x1b?tF\x14?\xa1\xd6t?131\x00\x00\x00\xe0@\x00\x00\x00\x00*""\x1c\x00\x0b\x1f7_\t0\xba',
        oem.messages.BESTPOS_B1F6,
        [
            'solution_status', 'position_type', 'latitude', 'longitude', 'height', 'undulation',
            'datum_id', 'latitude_std_dev', 'longitude_std_dev', 'height_std_dev', 'base_id',
            'diff_age','solution_age', 'num_svs', 'num_soln_svs', 'num_soln_L1_svs',
            'num_soln_multi_svs', 'measurement_source', 'ext_sol_stat', 'gal_and_bds_mask',
            'gps_and_glo_mask'
        ],
        [
            oem.enums.SolStatus.EDIE_UNKNOWN,
            oem.enums.SolType.WAAS,
            51.15043699323,
            -114.03067932462,
            1096.9772,
            -17.0,
            oem.enums.Datum.WGS84,
            0.6074000000953674,
            0.579200029373169,
            0.9563999772071838,
            '131',
            7.0,
            0.0,
            42,
            34,
            34,
            28,
            0,
            11,
            31,
            55
        ],
        id="BESTPOS Binary Unknown Enum"
    ),
    pytest.param(
        b'#RANGECMP2A,USB1,0,66.5,FINESTEERING,2378,227093.000,03000020,1fe3,32768;5,ffffffffff*58bf791d',
        oem.messages.RANGECMP2,
        ['range_data_length', 'range_data'],
        [
            5,
            [0xFF, 0xFF, 0xFF, 0xFF, 0xFF]
        ],
        id="RANGECMP2"
    ),
    pytest.param(
        b'#RANGEA,USB1,0,66.0,FINESTEERING,2378,230219.000,03000020,5103,32768;1,27,0,24627698.557,0.246,-129419430.405069,0.014,3666.953,42.6,344.455,0810dc04*1d271f23',
        oem.messages.RANGE,
        ['obs_length', 'obs'],
        [
            1,
            [[27, 0, 24627698.557, 0.246, -129419430.405069, 0.014, 3666.953, 42.6, 344.455, 135322628]]
        ],
        id="RANGEA"
    )

])
def test_field_names_and_values(
        data: bytes, exp_type: type, exp_fields: list, exp_values: list, decoder: oem.Decoder):
    """Test that the field names are correct."""
    # Act
    msg = decoder.decode(data)
    fields = msg.get_field_names()
    values = nest_values(msg)
    # Assert
    assert isinstance(msg, exp_type)
    assert fields == exp_fields, f"Expected fields: {exp_fields}, but got: {fields}"
    assert compare_with_floating_point(values, exp_values), f"Expected values: {exp_values}, but got: {values}"

@pytest.mark.parametrize("data, exp_name, exp_id, exp_string, exp_enum", [pytest.param(
        b'#FRESETR,COM1,0,73.0,UNKNOWN,0,0.000,00000000,06e5,0;OK*55c70910',
        'FRESET',
        1,
        'OK',
        oem.enums.Responses.RESPONSE_OK
        )])
def test_response(data: bytes, decoder: oem.Decoder, exp_name: str, exp_id: int, exp_string: str, exp_enum: oem.enums.Responses):
    """Tests that responses are decoded correctly."""
    # Act
    msg: oem.Response = decoder.decode(data)
    # Assert
    assert msg.name == exp_name
    assert msg.response_id == exp_id
    assert msg.response_string == exp_string
    assert msg.response_enum == exp_enum

@pytest.mark.parametrize("data, exp_string", [
    pytest.param(
        b'#SATEL4CONFIGR,COM1,0,44.0,UNKNOWN,0,0.000,00000000,d387,0;ERROR:Parameter 4 is out of range*0059f9b3\r\n',
        'ERROR:Parameter 4 is out of range',
        id='ASCII ERROR response'
        ),
    pytest.param(
        b'<ERROR:Invalid Message. Field = 1\r\n',
        'ERROR:Invalid Message. Field = 1',
        id='ABBREV ASCII ERROR response'
        )
])
def test_response_id_not_in_enumerators(data: bytes, exp_string: str, decoder: oem.Decoder):
    """Tests that a response whose ID is not in the Responses enumerators returns None for response_enum."""
    # Act
    msg: oem.Response = decoder.decode(data)
    # Assert
    assert msg.response_id == 0
    assert msg.response_string == exp_string
    assert msg.response_enum is None

def test_loglist_message_id_subfields(decoder: oem.Decoder):
    """Tests that each LOGLIST entry splits its message ID from the logged format."""
    # Arrange
    data = b"#LOGLISTA,COM1,0,63.5,FINESTEERING,2172,164226.000,02010000,c00c,16248;6,COM1,RXSTATUSEVENTA,ONNEW,0.000000,0.000000,HOLD,COM1,INTERFACEMODE,ONTIME,20.000000,0.000000,NOHOLD,COM1,LOGLISTA,ONCE,0.000000,0.000000,NOHOLD,COM2,RXSTATUSEVENTA,ONNEW,0.000000,0.000000,HOLD,CCOM1,INSPVACMPB,ONTIME,0.050000,0.000000,HOLD,CCOM1,INSPVASDCMPB,ONTIME,1.000000,0.000000,HOLD*53104c0f\r\n"
    # Act
    msg = decoder.decode(data)
    # Assert
    assert all(isinstance(entry.message_id, oem.messages.MessageId) for entry in msg.log_list)
    assert [(entry.message_id.message_id, entry.message_id.format) for entry in msg.log_list] == [
        (94, oem.enums.MessageFormat.ASCII),
        (3, oem.enums.MessageFormat.ABBREVIATED_ASCII),
        (5, oem.enums.MessageFormat.ASCII),
        (94, oem.enums.MessageFormat.ASCII),
        (1889, oem.enums.MessageFormat.BINARY),
        (1890, oem.enums.MessageFormat.BINARY),
    ]

@pytest.mark.parametrize("data, exp_dict", [
    (
        b'#SATVIS2A,USB1,1,64.0,FINESTEERING,2379,485000.000,02000020,a867,32768;QZSS,TRUE,TRUE,5,194,1,13.5,306.6,142.865,142.827,195,1,-19.6,268.0,-241.672,-241.710,199,1,-25.6,293.3,-3.932,-3.970,200,16,-41.5,329.5,-3.242,-3.280,196,16,-48.1,278.4,327.067,327.029*c8e214c6\r\n',
        {'system_type': oem.enums.SystemType.QZSS,
         'is_sat_vis_valid': True,
         'was_gnss_almanac_used': True,
         'sat_vis_list_length': 5,
         'sat_vis_list': [
             {'id': {'prn': 194, 'frequency_channel': 0}, 'sat_health': 1, 'elevation': 13.5, 'azimuth': 306.6, 'true_doppler': 142.865, 'apparent_doppler': 142.827},
             {'id': {'prn': 195, 'frequency_channel': 0}, 'sat_health': 1, 'elevation': -19.6, 'azimuth': 268.0, 'true_doppler': -241.672, 'apparent_doppler': -241.71},
             {'id': {'prn': 199, 'frequency_channel': 0}, 'sat_health': 1, 'elevation': -25.6, 'azimuth': 293.3, 'true_doppler': -3.932, 'apparent_doppler': -3.97},
             {'id': {'prn': 200, 'frequency_channel': 0}, 'sat_health': 16, 'elevation': -41.5, 'azimuth': 329.5, 'true_doppler': -3.242, 'apparent_doppler': -3.28},
             {'id': {'prn': 196, 'frequency_channel': 0}, 'sat_health': 16, 'elevation': -48.1, 'azimuth': 278.4, 'true_doppler': 327.067, 'apparent_doppler': 327.029}
         ],
         'header': {
             'message_id': 1043,
             'message_type': 32,
             'port_address': 1440,
             'length': 0,
             'sequence': 1,
             'idle_time': 128,
             'time_status': ne.TIME_STATUS.FINESTEERING,
             'week': 2379,
             'milliseconds': 485000000.000,
             'receiver_status': 33554464,
             'message_definition_crc': 43111,
             'receiver_sw_version': 32768
         }
        }
    )
])
def test_to_dict(data: bytes, exp_dict: dict, decoder: oem.Decoder):
    """Test that the to_dict method works correctly."""
    # Act
    msg = decoder.decode(data)
    dict_msg = msg.to_dict()
    # Assert
    assert compare_with_floating_point(dict_msg, exp_dict), f"Expected dict: {exp_dict}, but got: {dict_msg}"

@pytest.mark.parametrize("data, exp_name, exp_id, exp_string, exp_enum", [pytest.param(
        b'#FRESETR,COM1,0,73.0,UNKNOWN,0,0.000,00000000,06e5,0;OK*55c70910',
        'FRESET',
        1,
        'OK',
        oem.enums.Responses.RESPONSE_OK
        )])
def test_response(data: bytes, decoder: oem.Decoder, exp_name: str, exp_id: int, exp_string: str, exp_enum: oem.enums.Responses):
    """Tests that responses are decoded correctly."""
    # Act
    msg: oem.Response = decoder.decode(data)
    # Assert
    assert msg.name == exp_name
    assert msg.response_id == exp_id
    assert msg.response_string == exp_string
    assert msg.response_enum == exp_enum
