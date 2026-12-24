#!/usr/bin/env python3
########################################################################
#
# COPYRIGHT NovAtel Inc, 2026. All rights reserved.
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
########################################################################
#                            DESCRIPTION
#
# \file converter_components_live.py
# \brief Demonstrate how to use the Python API for converting OEM
# messages using the low-level components with framer "peek" for
# handling real-time data.
#
# Normally, an OEM framer/parser cannot consume a complete abbreviated
# ASCII frame until it has received two bytes after the line ending. This
# example demonstrates how framer.peek() can be used to consume and
# decode complete frames as soon as they arrive without waiting for the
# next frame/response.
########################################################################

import logging
from binascii import hexlify

import novatel_edie as ne
import novatel_edie.oem as oem
from novatel_edie import DECODE_FORMAT, ENCODE_FORMAT, CPP_PRETTY_VERSION
import novatel_edie.oem.messages as oem_msgs

from common_setup import setup_example_logging, handle_args

# Read the input file in small chunks to imitate data arriving from a receiver
CHUNK_SIZE = 256

logger = logging.getLogger(__name__)


def format_frame(frame, frame_format):
    """Format the frame into a human-readable string."""
    if frame_format in [DECODE_FORMAT.BINARY, ENCODE_FORMAT.BINARY, ENCODE_FORMAT.FLATTENED_BINARY]:
        return hexlify(frame, sep=" ").decode("ascii").upper()
    return frame


def decoded_messages(framer, decoder):
    """Decode and consume each frame in the framer's buffer, stopping when more data is needed.

    Yields:
        The frame, its metadata and the decoded message.
    """
    while True:
        try:
            frame, meta, known_complete = framer.peek()
        except ne.BufferEmptyException:
            return

        if meta.format == DECODE_FORMAT.UNKNOWN:
            framer.flush(meta.length)  # These bytes can't be part of any frame
            continue

        if not known_complete:
            # Other formats have an end delimiter or a length, so the framer knows when they're complete
            if meta.format != DECODE_FORMAT.ABB_ASCII:
                return
            # The framer needs two bytes after a line ending to know whether the message ends there, so drop
            # anything after the last line ending. If that's only part of the message, it fails to decode.
            line_end = frame.rfind(b"\r\n")
            if line_end < 0:
                return
            frame = frame[:line_end + 2]

        try:
            header = decoder.decode_header(frame, meta)
            message = decoder.decode_payload(frame[meta.header_length:], header, meta)
        except (ne.NovatelEdieException, RuntimeError) as e:
            if not known_complete:
                return  # The frame may just be incomplete, so wait for more data
            logger.warning(f"Discarding a complete frame that failed to decode: {e}")
            framer.flush(len(frame))
            continue

        # Consume only the decoded frame. meta.length from peek() includes any bytes trimmed from it.
        framer.flush(len(frame))
        yield frame, meta, message


def main():
    """Example live framer usage."""
    # Setup logging
    setup_example_logging(logging.WARNING)
    logger.info(f"Decoder library information:\n{CPP_PRETTY_VERSION}")

    # Handle CLI arguments
    input_file, encode_format = handle_args(logger)

    # Set up the EDIE components
    framer = oem.Framer()
    framer.report_unknown_bytes = True
    framer.payload_only = False  # peek() doesn't support payload-only framing
    framer.frame_json = False
    decoder = oem.Decoder()
    my_filter = oem.Filter()

    with open(input_file, "rb") as input_stream:
        while read_data := input_stream.read(min(CHUNK_SIZE, framer.available_space)):
            written_bytes = framer.write(read_data)
            if written_bytes != len(read_data):
                raise ne.FailureException(
                    f'Wrote {written_bytes} bytes, expected {len(read_data)} bytes.')

            # The message is decoded before filtering, because decoding is what shows that a peeked frame is complete
            for frame, meta, message in decoded_messages(framer, decoder):
                logger.info(f"Framed ({len(frame)}): {format_frame(frame, meta.format)}")

                # Filter the log, pass over it if we don't want it.
                if not my_filter.do_filtering(meta):
                    continue

                # Get info from the log.
                if isinstance(message, oem_msgs.RANGE):
                    obs = message.obs
                    for ob in obs:
                        value = ob.psr
                        pass

                # Re-encode the log
                if isinstance(message, oem.Message):
                    encoded_message = message.to_ascii()


if __name__ == "__main__":
    main()
