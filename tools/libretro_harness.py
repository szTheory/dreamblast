"""Headless ctypes driver for the Dreamblast libretro core.

Standard library only. The driver declares all 25 libretro entry points, installs
the callbacks, and exercises the core's ABI, run, admission and input stages. It
prints one JSON report to stdout and exits 0 on pass or 1 on failure. A failure
names the failing field instead of emitting a raw traceback.

Run it inside the Linux x86_64 build container; the core is a Linux module.
"""

import argparse
import ctypes
import hashlib
import json
import os
import re
import runpy
import shutil
import statistics
import sys
import tempfile
import time

RETRO_API_VERSION = 1
RETRO_DEVICE_JOYPAD = 1

RETRO_DEVICE_ID_JOYPAD_B = 0
RETRO_DEVICE_ID_JOYPAD_Y = 1
RETRO_DEVICE_ID_JOYPAD_SELECT = 2
RETRO_DEVICE_ID_JOYPAD_START = 3
RETRO_DEVICE_ID_JOYPAD_UP = 4
RETRO_DEVICE_ID_JOYPAD_DOWN = 5
RETRO_DEVICE_ID_JOYPAD_LEFT = 6
RETRO_DEVICE_ID_JOYPAD_RIGHT = 7
RETRO_DEVICE_ID_JOYPAD_A = 8
RETRO_DEVICE_ID_JOYPAD_X = 9
RETRO_DEVICE_ID_JOYPAD_L = 10
RETRO_DEVICE_ID_JOYPAD_R = 11

RETRO_ENVIRONMENT_GET_CAN_DUPE = 3
RETRO_ENVIRONMENT_SET_MESSAGE = 6
RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL = 8
RETRO_ENVIRONMENT_SET_PIXEL_FORMAT = 10
RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS = 11
RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION = 59
RETRO_ENVIRONMENT_SET_MESSAGE_EXT = 60

RETRO_PIXEL_FORMAT_RGB565 = 2

RETRO_LOG_INFO = 1
RETRO_MESSAGE_TARGET_ALL = 0
RETRO_MESSAGE_TYPE_NOTIFICATION = 0

FRAME_WIDTH = 320
FRAME_HEIGHT = 240
FRAME_PITCH = 640

# Host status colours of a disc session (RGB565).
RUNNING_COLOUR = 0x2104
RETURNED_COLOUR = 0x0300
STOPPED_COLOUR = 0x8000
FRAME_TEXT_COLOUR = 0xFFFF

# Status frame layout: the footer is drawn in every state at scale 1; the serial
# prefix is drawn in the returned state at scale 2, two rows of sixteen digits.
FRAME_FOOTER = "HOST STATUS - NO GUEST VIDEO"
FRAME_FOOTER_X = 76
FRAME_FOOTER_Y = 222
FRAME_FOOTER_SCALE = 1
FRAME_FOOTER_ADVANCE = 6
FRAME_HEX_X = 64
FRAME_HEX_ROW1_Y = 120
FRAME_HEX_ROW2_Y = 140
FRAME_HEX_SCALE = 2
FRAME_HEX_ADVANCE = 12
FRAME_HEX_DIGITS = 16
FRAME_SERIAL_BYTES = 16

# The decoder's own 5x7 bitmaps, written as rows of five characters. They cover
# the hex digits and the footer letters, hyphen and space; a cell matching none
# of them is a decode failure, never a guess.
GLYPHS = {
    "0": (".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."),
    "1": ("..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."),
    "2": (".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"),
    "3": ("####.", "....#", "....#", ".###.", "....#", "....#", "####."),
    "4": ("...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."),
    "5": ("#####", "#....", "####.", "....#", "....#", "#...#", ".###."),
    "6": ("..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."),
    "7": ("#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."),
    "8": (".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."),
    "9": (".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."),
    "A": (".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"),
    "B": ("####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."),
    "C": (".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."),
    "D": ("###..", "#..#.", "#...#", "#...#", "#...#", "#..#.", "###.."),
    "E": ("#####", "#....", "#....", "####.", "#....", "#....", "#####"),
    "F": ("#####", "#....", "#....", "####.", "#....", "#....", "#...."),
    "G": (".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".####"),
    "H": ("#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"),
    "I": (".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."),
    "N": ("#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"),
    "O": (".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."),
    "S": (".####", "#....", "#....", ".###.", "....#", "....#", "####."),
    "T": ("#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."),
    "U": ("#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."),
    "V": ("#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."),
    " ": (".....", ".....", ".....", ".....", ".....", ".....", "....."),
    "-": (".....", ".....", ".....", "#####", ".....", ".....", "....."),
}
GLYPH_BY_ROWS = {
    tuple(int(row.replace(".", "0").replace("#", "1"), 2) for row in rows): glyph
    for glyph, rows in GLYPHS.items()
}

DEFAULT_DISC_SEED = 7

NEUTRAL_COLOUR = 0x07E0
PRESSED_COLOUR = 0xF800
MARKER_VALUE = 0x7E57
PROBE_NEUTRAL = 0xFFFF
PROBE_X = 0
PROBE_Y = 238

REQUIRED_DESCRIPTOR_IDS = {
    RETRO_DEVICE_ID_JOYPAD_B,
    RETRO_DEVICE_ID_JOYPAD_Y,
    RETRO_DEVICE_ID_JOYPAD_SELECT,
    RETRO_DEVICE_ID_JOYPAD_START,
    RETRO_DEVICE_ID_JOYPAD_UP,
    RETRO_DEVICE_ID_JOYPAD_DOWN,
    RETRO_DEVICE_ID_JOYPAD_LEFT,
    RETRO_DEVICE_ID_JOYPAD_RIGHT,
    RETRO_DEVICE_ID_JOYPAD_A,
    RETRO_DEVICE_ID_JOYPAD_X,
}

_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Python runs isolated (-I), so the tools directory is not importable by default.
sys.path.insert(0, os.path.join(_ROOT, "tools"))
import disc_faults  # noqa: E402
import disc_image  # noqa: E402
_VERIFICATION = runpy.run_path(os.path.join(_ROOT, "tools", "verification.py"))
DISPLAY_VERSION = _VERIFICATION["project_version"](_ROOT) + "-prerelease"

EXPECTED_SYSTEM_INFO = {
    "library_name": b"Dreamblast",
    "library_version": DISPLAY_VERSION.encode("ascii"),
    "valid_extensions": b"bin|BIN|gdi|GDI",
    "need_fullpath": True,
    "block_extract": True,
}

EXPECTED_INFO = {
    "display_name": "Dreamblast (Direct-Load Scene and Synthetic Disc Boot)",
    "categories": "Emulator",
    "corename": "Dreamblast",
    "supported_extensions": "bin|BIN|gdi|GDI",
    "license": "Apache-2.0",
    "permissions": "",
    "display_version": DISPLAY_VERSION,
    "manufacturer": "Dreamblast",
    "systemname": "Dreamblast Direct-Load",
    "systemid": "dreamblast",
    "supports_no_game": "false",
    "needs_fullpath": "true",
    "authors": "Dreamblast contributors",
    "notes": ("Direct-load scene images, and synthetic generated .gdi discs that boot to a host "
              "status frame with no guest video; no retail Dreamcast games and no rendering."),
}

REFUSED_PREFIX = "DREAMBLAST libretro: refused "
LOADED_PREFIX = "DREAMBLAST libretro: loaded "
LOADED_PATTERN = re.compile(r"^DREAMBLAST libretro: loaded (\d+) bytes \(scene\)$")
LOADED_DISC_PATTERN = re.compile(r"^DREAMBLAST libretro: loaded (\d+) bytes \(disc\)$")

OTHER_DISC_SUFFIXES = ("cdi", "iso", "chd", "cue")

# Fault name -> the reason the disc unit reports, equal to the end-to-end matrix of the
# command-line boot tool. One shared table keeps the harness and the boot suite honest;
# the stage compares its key set with disc_image.FAULTS so a new fault cannot be skipped.
FAULT_REASONS = disc_faults.REASONS

# The core advances one slice per 1/60 s of accumulated monotonic time and
# clamps each retro_run's elapsed time at 100 ms. Sleeping past that clamp makes
# every call advance exactly DB_LIBRETRO_MAX_SLICES (6) slices regardless of host
# load, so the run and input evidence is deterministic instead of wall-clock
# driven.
FRAME_SLEEP_SECONDS = 0.12


class HarnessError(Exception):
    """A named harness failure."""


class RetroSystemInfo(ctypes.Structure):
    _fields_ = [
        ("library_name", ctypes.c_char_p),
        ("library_version", ctypes.c_char_p),
        ("valid_extensions", ctypes.c_char_p),
        ("need_fullpath", ctypes.c_bool),
        ("block_extract", ctypes.c_bool),
    ]


class RetroGameGeometry(ctypes.Structure):
    _fields_ = [
        ("base_width", ctypes.c_uint),
        ("base_height", ctypes.c_uint),
        ("max_width", ctypes.c_uint),
        ("max_height", ctypes.c_uint),
        ("aspect_ratio", ctypes.c_float),
    ]


class RetroSystemTiming(ctypes.Structure):
    _fields_ = [("fps", ctypes.c_double), ("sample_rate", ctypes.c_double)]


class RetroSystemAVInfo(ctypes.Structure):
    _fields_ = [("geometry", RetroGameGeometry), ("timing", RetroSystemTiming)]


class RetroGameInfo(ctypes.Structure):
    _fields_ = [
        ("path", ctypes.c_char_p),
        ("data", ctypes.c_void_p),
        ("size", ctypes.c_size_t),
        ("meta", ctypes.c_char_p),
    ]


class RetroInputDescriptor(ctypes.Structure):
    _fields_ = [
        ("port", ctypes.c_uint),
        ("device", ctypes.c_uint),
        ("index", ctypes.c_uint),
        ("id", ctypes.c_uint),
        ("description", ctypes.c_char_p),
    ]


class RetroMessage(ctypes.Structure):
    _fields_ = [("msg", ctypes.c_char_p), ("frames", ctypes.c_uint)]


class RetroMessageExt(ctypes.Structure):
    _fields_ = [
        ("msg", ctypes.c_char_p),
        ("duration", ctypes.c_uint),
        ("priority", ctypes.c_uint),
        ("level", ctypes.c_int),
        ("target", ctypes.c_int),
        ("type", ctypes.c_int),
        ("progress", ctypes.c_int8),
    ]


ENV = ctypes.CFUNCTYPE(ctypes.c_bool, ctypes.c_uint, ctypes.c_void_p)
VIDEO = ctypes.CFUNCTYPE(
    None, ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint, ctypes.c_size_t)
AUDIO = ctypes.CFUNCTYPE(None, ctypes.c_int16, ctypes.c_int16)
AUDIO_BATCH = ctypes.CFUNCTYPE(
    ctypes.c_size_t, ctypes.POINTER(ctypes.c_int16), ctypes.c_size_t)
POLL = ctypes.CFUNCTYPE(None)
STATE = ctypes.CFUNCTYPE(
    ctypes.c_int16, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint)


def require(condition, message):
    if not condition:
        raise HarnessError(message)


def capture_stderr(function):
    """Run function with fd 2 redirected to a pipe and return its stderr text."""
    saved = os.dup(2)
    read_fd, write_fd = os.pipe()
    os.dup2(write_fd, 2)
    os.close(write_fd)
    try:
        result = function()
    finally:
        os.dup2(saved, 2)
        os.close(saved)
    chunks = []
    while True:
        chunk = os.read(read_fd, 65536)
        if not chunk:
            break
        chunks.append(chunk)
    os.close(read_fd)
    return result, b"".join(chunks).decode("utf-8", "replace")


def make_game_info(path):
    return RetroGameInfo(path=path.encode("utf-8"), data=None, size=0, meta=None)


def parse_info(path):
    parsed = {}
    with open(path, "r", encoding="utf-8") as stream:
        for raw in stream:
            line = raw.strip()
            if not line or line.startswith("#") or line.startswith(";"):
                continue
            require("=" in line, "malformed .info line: " + line)
            key, value = line.split("=", 1)
            key = key.strip()
            value = value.strip()
            if len(value) >= 2 and value[0] == '"' and value[-1] == '"':
                value = value[1:-1]
            parsed[key] = value
    return parsed


def compare_info(parsed, expected):
    missing = sorted(set(expected) - set(parsed))
    extra = sorted(set(parsed) - set(expected))
    require(not missing, ".info missing keys: " + ", ".join(missing))
    require(not extra, ".info unexpected keys: " + ", ".join(extra))
    for key in sorted(expected):
        require(parsed[key] == expected[key],
                ".info field {0}: {1!r} != {2!r}".format(key, parsed[key], expected[key]))


def pixel(frame, x, y):
    offset = y * frame["pitch"] + x * 2
    data = frame["data"]
    return data[offset] | (data[offset + 1] << 8)


def last_frame(frames):
    for frame in reversed(frames):
        if frame["data"] is not None:
            return frame
    return None


def frame_digest(frame):
    return hashlib.sha256(frame["data"]).hexdigest()


def frame_values(frame):
    """Every distinct RGB565 value in a frame."""
    data = frame["data"]
    return {data[offset] | (data[offset + 1] << 8)
            for offset in range(0, len(data), 2)}


def decode_cells(frame, origin_x, y, scale, advance, count, background):
    """Decode count 5x7 glyph cells at the given origin, scale and advance.

    Every sampled cell pixel must be a solid scale x scale block of either the
    background or the text colour, and the whole 5x7 pattern must match one of
    this decoder's own bitmaps; anything else raises instead of guessing.
    """
    text = []
    for cell in range(count):
        x = origin_x + cell * advance
        rows = []
        for row in range(7):
            bits = 0
            for column in range(5):
                sample_x = x + column * scale
                sample_y = y + row * scale
                sample = pixel(frame, sample_x, sample_y)
                require(sample in (background, FRAME_TEXT_COLOUR),
                        "cell {0} row {1} column {2}: unexpected colour {3:#06x}".format(
                            cell, row, column, sample))
                for dy in range(scale):
                    for dx in range(scale):
                        require(pixel(frame, sample_x + dx, sample_y + dy) == sample,
                                "cell {0} row {1} column {2}: scaled block is not one colour".format(
                                    cell, row, column))
                bits = (bits << 1) | (1 if sample == FRAME_TEXT_COLOUR else 0)
            rows.append(bits)
        glyph = GLYPH_BY_ROWS.get(tuple(rows))
        require(glyph is not None,
                "cell {0} at ({1}, {2}) matches no known glyph".format(cell, x, y))
        text.append(glyph)
    return "".join(text)


def with_flipped_pixel(frame, x, y, background):
    """A copy of the frame with one pixel inverted; feeds the planted decoder control."""
    data = bytearray(frame["data"])
    offset = y * frame["pitch"] + x * 2
    value = data[offset] | (data[offset + 1] << 8)
    replacement = background if value == FRAME_TEXT_COLOUR else FRAME_TEXT_COLOUR
    data[offset] = replacement & 0xFF
    data[offset + 1] = replacement >> 8
    return dict(frame, data=bytes(data))


def bar_position(frame):
    for x in range(FRAME_WIDTH):
        if pixel(frame, x, 120) != 0:
            return x
    return None


class Driver:
    def __init__(self, core_path):
        self.lib = ctypes.CDLL(core_path, mode=ctypes.RTLD_LOCAL)
        self.frames = []
        self.pressed = set()
        self.env_log = []
        self.messages = []
        # Interface version answered to the message probe: 1 (ext messages), 0
        # (legacy fallback) or None (the probe is answered false).
        self.message_version = 1
        # "current" answers input from the live press set; "lagged" answers from
        # the snapshot taken at the previous call, the planted-late shim.
        self.state_mode = "current"
        self._visible_pressed = frozenset()
        self._next_pressed = frozenset()
        self._last_call_began = None
        self.phase = "setup"
        self.descriptors = None
        self.can_dupe = False
        self.pixel_format = None
        self.refuse_pixel_format = False
        self.performance_level = None
        self._declare_symbols()
        self.env_cb = ENV(self._environment)
        self.video_cb = VIDEO(self._video)
        self.audio_cb = AUDIO(self._audio)
        self.audio_batch_cb = AUDIO_BATCH(self._audio_batch)
        self.poll_cb = POLL(self._poll)
        self.state_cb = STATE(self._state)
        self._keepalive = (
            self.env_cb, self.video_cb, self.audio_cb,
            self.audio_batch_cb, self.poll_cb, self.state_cb,
        )
        self.phase = "set_environment"
        self.lib.retro_set_environment(self.env_cb)
        self.phase = "setup"
        self.lib.retro_set_video_refresh(self.video_cb)
        self.lib.retro_set_audio_sample(self.audio_cb)
        self.lib.retro_set_audio_sample_batch(self.audio_batch_cb)
        self.lib.retro_set_input_poll(self.poll_cb)
        self.lib.retro_set_input_state(self.state_cb)

    def _declare_symbols(self):
        lib = self.lib
        lib.retro_set_environment.argtypes = [ENV]
        lib.retro_set_environment.restype = None
        lib.retro_set_video_refresh.argtypes = [VIDEO]
        lib.retro_set_video_refresh.restype = None
        lib.retro_set_audio_sample.argtypes = [AUDIO]
        lib.retro_set_audio_sample.restype = None
        lib.retro_set_audio_sample_batch.argtypes = [AUDIO_BATCH]
        lib.retro_set_audio_sample_batch.restype = None
        lib.retro_set_input_poll.argtypes = [POLL]
        lib.retro_set_input_poll.restype = None
        lib.retro_set_input_state.argtypes = [STATE]
        lib.retro_set_input_state.restype = None
        lib.retro_init.argtypes = []
        lib.retro_init.restype = None
        lib.retro_deinit.argtypes = []
        lib.retro_deinit.restype = None
        lib.retro_api_version.argtypes = []
        lib.retro_api_version.restype = ctypes.c_uint
        lib.retro_get_system_info.argtypes = [ctypes.POINTER(RetroSystemInfo)]
        lib.retro_get_system_info.restype = None
        lib.retro_get_system_av_info.argtypes = [ctypes.POINTER(RetroSystemAVInfo)]
        lib.retro_get_system_av_info.restype = None
        lib.retro_set_controller_port_device.argtypes = [ctypes.c_uint, ctypes.c_uint]
        lib.retro_set_controller_port_device.restype = None
        lib.retro_reset.argtypes = []
        lib.retro_reset.restype = None
        lib.retro_run.argtypes = []
        lib.retro_run.restype = None
        lib.retro_serialize_size.argtypes = []
        lib.retro_serialize_size.restype = ctypes.c_size_t
        lib.retro_serialize.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
        lib.retro_serialize.restype = ctypes.c_bool
        lib.retro_unserialize.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
        lib.retro_unserialize.restype = ctypes.c_bool
        lib.retro_cheat_reset.argtypes = []
        lib.retro_cheat_reset.restype = None
        lib.retro_cheat_set.argtypes = [ctypes.c_uint, ctypes.c_bool, ctypes.c_char_p]
        lib.retro_cheat_set.restype = None
        lib.retro_load_game.argtypes = [ctypes.POINTER(RetroGameInfo)]
        lib.retro_load_game.restype = ctypes.c_bool
        lib.retro_load_game_special.argtypes = [
            ctypes.c_uint, ctypes.POINTER(RetroGameInfo), ctypes.c_size_t]
        lib.retro_load_game_special.restype = ctypes.c_bool
        lib.retro_unload_game.argtypes = []
        lib.retro_unload_game.restype = None
        lib.retro_get_region.argtypes = []
        lib.retro_get_region.restype = ctypes.c_uint
        lib.retro_get_memory_data.argtypes = [ctypes.c_uint]
        lib.retro_get_memory_data.restype = ctypes.c_void_p
        lib.retro_get_memory_size.argtypes = [ctypes.c_uint]
        lib.retro_get_memory_size.restype = ctypes.c_size_t

    def _environment(self, command, data):
        if command == RETRO_ENVIRONMENT_GET_CAN_DUPE:
            ctypes.cast(data, ctypes.POINTER(ctypes.c_bool))[0] = True
            self.can_dupe = True
            self.env_log.append((self.phase, command, True))
            return True
        if command == RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
            value = ctypes.cast(data, ctypes.POINTER(ctypes.c_uint))[0]
            self.performance_level = value
            self.env_log.append((self.phase, command, value))
            return True
        if command == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
            if self.refuse_pixel_format:
                self.env_log.append((self.phase, command, None))
                return False
            value = ctypes.cast(data, ctypes.POINTER(ctypes.c_int))[0]
            self.pixel_format = value
            self.env_log.append((self.phase, command, value))
            return True
        if command == RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
            self.descriptors = self._read_descriptors(data)
            self.env_log.append((self.phase, command, len(self.descriptors)))
            return True
        if command == RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION:
            if self.message_version is None:
                self.env_log.append((self.phase, command, None))
                return False
            ctypes.cast(data, ctypes.POINTER(ctypes.c_uint))[0] = self.message_version
            self.env_log.append((self.phase, command, self.message_version))
            return True
        if command == RETRO_ENVIRONMENT_SET_MESSAGE_EXT:
            message = ctypes.cast(data, ctypes.POINTER(RetroMessageExt))[0]
            text = message.msg.decode("utf-8", "replace") if message.msg else ""
            self.messages.append({
                "phase": self.phase, "kind": "ext", "text": text,
                "duration": message.duration, "priority": message.priority,
                "level": message.level, "target": message.target,
                "type": message.type, "progress": message.progress,
            })
            self.env_log.append((self.phase, command, text))
            return True
        if command == RETRO_ENVIRONMENT_SET_MESSAGE:
            message = ctypes.cast(data, ctypes.POINTER(RetroMessage))[0]
            text = message.msg.decode("utf-8", "replace") if message.msg else ""
            self.messages.append({
                "phase": self.phase, "kind": "legacy", "text": text,
                "frames": message.frames,
            })
            self.env_log.append((self.phase, command, text))
            return True
        self.env_log.append((self.phase, command, None))
        return False

    def _read_descriptors(self, data):
        descriptors = []
        pointer = ctypes.cast(data, ctypes.POINTER(RetroInputDescriptor))
        for index in range(64):
            descriptor = pointer[index]
            if descriptor.description is None:
                break
            descriptors.append({
                "port": descriptor.port,
                "device": descriptor.device,
                "index": descriptor.index,
                "id": descriptor.id,
                "description": descriptor.description.decode("utf-8", "replace"),
            })
        else:
            raise HarnessError("input descriptor table is not NULL-terminated")
        return descriptors

    def _video(self, data, width, height, pitch):
        buffer = ctypes.string_at(data, pitch * height) if data else None
        self.frames.append({
            "data": buffer, "width": width, "height": height, "pitch": pitch,
        })

    def _audio(self, left, right):
        del left, right

    def _audio_batch(self, data, frames):
        del data, frames
        return 0

    def _poll(self):
        self._visible_pressed = self._next_pressed
        self._next_pressed = frozenset(self.pressed)

    def _state(self, port, device, index, identifier):
        pressed = self.pressed if self.state_mode == "current" else self._visible_pressed
        if (port == 0 and device == RETRO_DEVICE_JOYPAD and index == 0
                and identifier in pressed):
            return 1
        return 0

    def run_frames(self, count):
        start = len(self.frames)
        for _ in range(count):
            time.sleep(FRAME_SLEEP_SECONDS)
            self.lib.retro_run()
        return self.frames[start:]

    def run_calls(self, count, sleep=True):
        """Run count calls; return the new frames and the measured gap before each immediate call."""
        start = len(self.frames)
        gaps = []
        for _ in range(count):
            if sleep:
                time.sleep(FRAME_SLEEP_SECONDS)
            began = time.monotonic()
            if not sleep and self._last_call_began is not None:
                gaps.append(began - self._last_call_began)
            self._last_call_began = began
            self.lib.retro_run()
        return self.frames[start:], gaps

    def load(self, path):
        game = make_game_info(path)
        self.messages = []
        self.phase = "load_game"
        loaded, stderr = capture_stderr(
            lambda: self.lib.retro_load_game(ctypes.byref(game)))
        self.phase = "after_load"
        return loaded, stderr


def stage_abi(driver, args, report):
    report["api_version"] = driver.lib.retro_api_version()
    require(report["api_version"] == RETRO_API_VERSION, "retro_api_version != 1")

    info = RetroSystemInfo()
    driver.lib.retro_get_system_info(ctypes.byref(info))
    actual_info = {
        "library_name": info.library_name,
        "library_version": info.library_version,
        "valid_extensions": info.valid_extensions,
        "need_fullpath": bool(info.need_fullpath),
        "block_extract": bool(info.block_extract),
    }
    for key, expected in EXPECTED_SYSTEM_INFO.items():
        require(actual_info[key] == expected,
                "system_info {0}: {1!r} != {2!r}".format(key, actual_info[key], expected))

    av = RetroSystemAVInfo()
    driver.lib.retro_get_system_av_info(ctypes.byref(av))
    require(av.geometry.base_width == FRAME_WIDTH, "base_width")
    require(av.geometry.base_height == FRAME_HEIGHT, "base_height")
    require(av.geometry.max_width == FRAME_WIDTH, "max_width")
    require(av.geometry.max_height == FRAME_HEIGHT, "max_height")
    require(abs(av.geometry.aspect_ratio - (4.0 / 3.0)) < 1e-6, "aspect_ratio")
    require(abs(av.timing.fps - 60.0) < 1e-9, "timing.fps")
    require(abs(av.timing.sample_rate - 44100.0) < 1e-9, "timing.sample_rate")

    with tempfile.TemporaryDirectory() as temporary:
        if args.image is not None:
            image_path = os.path.abspath(args.image)
        else:
            image_path = os.path.join(temporary, "abi.bin")
            with open(image_path, "wb") as stream:
                stream.write(b"\x09\x00")
        loaded, stderr = driver.load(image_path)
        require(loaded is True, "abi load returned false")
        loaded_lines = [line for line in stderr.splitlines()
                        if line.startswith(LOADED_PREFIX)]
        require(len(loaded_lines) == 1,
                "abi load expected one loaded line, got {0!r}".format(stderr))
        match = LOADED_PATTERN.fullmatch(loaded_lines[0])
        require(match is not None, "abi loaded line format: " + loaded_lines[0])
        require(int(match.group(1)) == os.path.getsize(image_path),
                "abi loaded byte count")
        report["loaded_line"] = loaded_lines[0]

    format_events = [entry for entry in driver.env_log
                     if entry[1] == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT]
    require(format_events, "SET_PIXEL_FORMAT was never issued")
    require(not any(entry[0] == "set_environment" for entry in format_events),
            "SET_PIXEL_FORMAT was issued during retro_set_environment")
    require(any(entry[0] == "load_game" for entry in format_events),
            "SET_PIXEL_FORMAT was not issued during retro_load_game")
    require(any(entry[2] == RETRO_PIXEL_FORMAT_RGB565 for entry in format_events),
            "SET_PIXEL_FORMAT did not request RGB565")

    descriptor_events = [entry for entry in driver.env_log
                         if entry[1] == RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS]
    require(descriptor_events, "SET_INPUT_DESCRIPTORS was never issued")
    require(driver.descriptors is not None, "input descriptors were not captured")
    descriptor_ids = {entry["id"] for entry in driver.descriptors}
    require(REQUIRED_DESCRIPTOR_IDS.issubset(descriptor_ids),
            "input descriptors missing ids: " +
            ", ".join(str(value) for value in sorted(
                REQUIRED_DESCRIPTOR_IDS - descriptor_ids)))

    performance_events = [entry for entry in driver.env_log
                          if entry[1] == RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL]
    require(performance_events, "SET_PERFORMANCE_LEVEL was never issued")
    require(any(entry[2] == 1 for entry in performance_events),
            "SET_PERFORMANCE_LEVEL was not 1")

    dupe_events = [entry for entry in driver.env_log
                   if entry[1] == RETRO_ENVIRONMENT_GET_CAN_DUPE]
    require(dupe_events, "GET_CAN_DUPE was never read")

    if args.info is not None:
        compare_info(parse_info(os.path.abspath(args.info)), EXPECTED_INFO)
        report["info"] = "parsed"

    report["system_info"] = {
        key: (value.decode("utf-8") if isinstance(value, bytes) else value)
        for key, value in actual_info.items()
    }
    report["av_info"] = {
        "width": av.geometry.base_width,
        "height": av.geometry.base_height,
        "aspect_ratio": round(av.geometry.aspect_ratio, 6),
        "fps": av.timing.fps,
        "sample_rate": av.timing.sample_rate,
    }
    report["pixel_format"] = driver.pixel_format
    report["performance_level"] = driver.performance_level
    report["descriptors"] = [entry["id"] for entry in driver.descriptors]


def stage_run(driver, args, report):
    require(args.image is not None, "run stage requires --image")
    image_path = os.path.abspath(args.image)
    image_size = os.path.getsize(image_path)

    loaded, stderr = driver.load(image_path)
    require(loaded is True, "retro_load_game returned false")
    loaded_lines = [line for line in stderr.splitlines()
                    if line.startswith(LOADED_PREFIX)]
    require(len(loaded_lines) == 1,
            "expected exactly one loaded line, got {0!r}".format(stderr))
    match = LOADED_PATTERN.fullmatch(loaded_lines[0])
    require(match is not None, "loaded line format: " + loaded_lines[0])
    require(int(match.group(1)) == image_size, "loaded byte count")
    if args.expect == "interactive":
        require(loaded_lines[0] == "DREAMBLAST libretro: loaded 484 bytes (scene)",
                "interactive loaded line: " + loaded_lines[0])
    report["loaded_line"] = loaded_lines[0]

    neutral_frames = driver.run_frames(20)
    driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_A)
    pressed_frames = driver.run_frames(20)
    driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_A)
    gap_frames = driver.run_frames(1)
    driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_SELECT)
    reset_frames = driver.run_frames(2)
    driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_SELECT)

    require(driver.lib.retro_serialize_size() == 0, "retro_serialize_size != 0")
    require(driver.lib.retro_serialize(None, 0) is False, "retro_serialize != false")
    require(driver.lib.retro_unserialize(None, 0) is False, "retro_unserialize != false")

    neutral_frame = last_frame(neutral_frames)
    pressed_frame = last_frame(pressed_frames)
    reset_frame = last_frame(reset_frames)
    require(neutral_frame is not None, "no neutral frame was presented")
    require(pressed_frame is not None, "no pressed frame was presented")
    require(reset_frame is not None, "no reset frame was presented")
    for name, frame in (("neutral", neutral_frame), ("pressed", pressed_frame),
                        ("reset", reset_frame)):
        require(frame["width"] == FRAME_WIDTH, name + " width")
        require(frame["height"] == FRAME_HEIGHT, name + " height")
        require(frame["pitch"] == FRAME_PITCH, name + " pitch")

    if args.expect == "interactive":
        tile_neutral = pixel(neutral_frame, 64, 64)
        tile_pressed = pixel(pressed_frame, 64, 64)
        tile_reset = pixel(reset_frame, 64, 64)
        require(tile_neutral == NEUTRAL_COLOUR,
                "neutral tile {0} != {1}".format(tile_neutral, NEUTRAL_COLOUR))
        require(tile_pressed == PRESSED_COLOUR,
                "pressed tile {0} != {1}".format(tile_pressed, PRESSED_COLOUR))
        require(frame_digest(neutral_frame) != frame_digest(pressed_frame),
                "neutral and pressed frame digests are identical")
        require(tile_reset == NEUTRAL_COLOUR,
                "reset tile {0} != {1}".format(tile_reset, NEUTRAL_COLOUR))
        require(frame_digest(reset_frame) == frame_digest(neutral_frame),
                "reset frame digest differs from the neutral frame")
        report["tile_neutral"] = tile_neutral
        report["tile_pressed"] = tile_pressed
        report["tile_reset"] = tile_reset
        report["neutral_digest"] = frame_digest(neutral_frame)
        report["pressed_digest"] = frame_digest(pressed_frame)
    elif args.expect == "motion":
        positions = []
        for frame in neutral_frames + pressed_frames:
            if frame["data"] is not None:
                position = bar_position(frame)
                if position is not None:
                    positions.append(position)
        distinct = sorted(set(positions))
        require(len(distinct) >= 3,
                "motion stage saw {0} distinct bar positions".format(len(distinct)))
        neutral_position = bar_position(neutral_frame)
        pressed_position = bar_position(pressed_frame)
        require(neutral_position is not None, "no neutral bar")
        require(pressed_position is not None, "no pressed bar")
        neutral_colour = pixel(neutral_frame, neutral_position, 120)
        pressed_colour = pixel(pressed_frame, pressed_position, 120)
        marker = pixel(pressed_frame, 319, 239)
        probe_neutral = pixel(neutral_frame, 0, 238)
        probe_pressed = pixel(pressed_frame, 0, 238)
        # Each retro_run advances exactly six slices, so the first presented
        # frame is the position after six slices. SELECT resets the machine and
        # the next frame replays that same position.
        initial_prefix = []
        for frame in neutral_frames:
            if frame["data"] is not None and len(initial_prefix) < 6:
                position = bar_position(frame)
                if position is not None:
                    initial_prefix.append(position)
        require(initial_prefix, "no initial bar")
        reset_frame = next(frame for frame in reset_frames
                           if frame["data"] is not None)
        reset_position = bar_position(reset_frame)
        before_frame = last_frame(gap_frames)
        before_position = bar_position(before_frame)
        report["initial_prefix"] = initial_prefix
        report["before_reset_position"] = before_position
        report["reset_position"] = reset_position
        require(neutral_colour == NEUTRAL_COLOUR, "neutral bar colour")
        require(pressed_colour == PRESSED_COLOUR, "pressed bar colour")
        require(marker == MARKER_VALUE, "marker value")
        require(probe_neutral == PROBE_NEUTRAL, "neutral probe word")
        require(probe_pressed == (PROBE_NEUTRAL & ~0x0004) & 0xFFFF,
                "pressed probe word")
        require(before_position != initial_prefix[0],
                "the bar did not move away from the start before SELECT")
        require(reset_position == initial_prefix[0],
                "SELECT did not replay the bar from the initial sequence")
        report["bar_positions"] = positions
        report["distinct_bar_positions"] = distinct
        report["neutral_colour"] = neutral_colour
        report["pressed_colour"] = pressed_colour
        report["marker"] = marker
        report["probe_neutral"] = probe_neutral
        report["probe_pressed"] = probe_pressed
        report["reset_position"] = reset_position
    else:
        require(frame_digest(neutral_frame) != frame_digest(pressed_frame),
                "neutral and pressed frame digests are identical")

    report["frames"] = len(driver.frames)
    report["serialize_size"] = driver.lib.retro_serialize_size()


def probe_zero_size_nonempty(path):
    try:
        descriptor = os.open(path, os.O_RDONLY)
    except OSError:
        return False
    try:
        status = os.fstat(descriptor)
        data = os.read(descriptor, 65536)
        return status.st_size == 0 and len(data) > 0
    finally:
        os.close(descriptor)


def probe_short_read(path):
    try:
        descriptor = os.open(path, os.O_RDONLY)
    except OSError:
        return False
    try:
        status = os.fstat(descriptor)
        data = os.read(descriptor, 65536)
        return 0 < status.st_size <= 65536 and len(data) < status.st_size
    finally:
        os.close(descriptor)


def stage_admission(driver, args, report):
    require(args.image is not None, "admission stage requires --image")
    valid_path = os.path.abspath(args.image)
    valid_size = os.path.getsize(valid_path)

    cases = []
    limitations = []
    with tempfile.TemporaryDirectory() as temporary:
        cases.append(("image_missing", os.path.join(temporary, "missing.bin"),
                      "image_missing"))
        directory = os.path.join(temporary, "directory")
        os.mkdir(directory)
        cases.append(("image_not_regular", directory, "image_not_regular"))
        empty = os.path.join(temporary, "empty.bin")
        with open(empty, "wb"):
            pass
        cases.append(("image_empty", empty, "image_empty"))
        odd = os.path.join(temporary, "odd.bin")
        with open(odd, "wb") as stream:
            stream.write(b"\x09\x00\x09")
        cases.append(("image_odd_length", odd, "image_odd_length"))
        large = os.path.join(temporary, "large.bin")
        with open(large, "wb") as stream:
            stream.write(b"\x09\x00" * 32768 + b"\x09")
        cases.append(("image_too_large", large, "image_too_large"))
        disc = os.path.join(temporary, "disc.cdi")
        with open(disc, "wb") as stream:
            stream.write(b"\x09\x00")
        cases.append(("disc_container_unsupported", disc,
                      "disc_container_unsupported"))
        for suffix in OTHER_DISC_SUFFIXES:
            # A nonexistent path: a refusal before any open names the container,
            # an open attempt would name an image or disc reason instead.
            cases.append(("disc_container_unsupported_" + suffix,
                          os.path.join(temporary, "absent." + suffix),
                          "disc_container_unsupported"))
        elf = os.path.join(temporary, "elf.bin")
        with open(elf, "wb") as stream:
            stream.write(b"\x7fELF")
        cases.append(("elf_profile_unsupported", elf, "elf_profile_unsupported"))
        chmod_path = os.path.join(temporary, "chmod.bin")
        with open(chmod_path, "wb") as stream:
            stream.write(b"\x09\x00")
        os.chmod(chmod_path, 0o000)
        if os.geteuid() != 0:
            cases.append(("image_unreadable", chmod_path, "image_unreadable"))
        else:
            limitations.append(
                "image_unreadable: chmod-000 control unavailable under uid 0")

        proc_path = "/proc/self/comm"
        if os.path.exists(proc_path) and probe_zero_size_nonempty(proc_path):
            cases.append(("image_grew", proc_path, "image_grew"))
        else:
            limitations.append(
                "image_grew: no zero-size procfs pseudo-file with content")

        sysfs_path = "/sys/devices/system/cpu/online"
        if os.path.exists(sysfs_path) and probe_short_read(sysfs_path):
            cases.append(("image_read_failed", sysfs_path, "image_read_failed"))
        else:
            limitations.append(
                "image_read_failed: no short-read pseudo-file on this host")

        limitations.append(
            "load_failed: db_load accepts every admitted scene image; "
            "reachable only on a db_create/db_load allocation failure")

        results = []
        for name, path, expected in cases:
            loaded, stderr = driver.load(path)
            require(loaded is False, name + ": retro_load_game returned true")
            refused = [line for line in stderr.splitlines()
                       if line.startswith(REFUSED_PREFIX)]
            require(len(refused) == 1,
                    name + ": expected one refused line, got {0!r}".format(stderr))
            actual = refused[0][len(REFUSED_PREFIX):].strip()
            require(actual == expected,
                    name + ": token {0!r} != {1!r}".format(actual, expected))
            require(LOADED_PREFIX not in stderr, name + ": emitted a loaded line")
            results.append({
                "case": name, "expected": expected, "actual": actual,
                "available": True,
            })

        loaded, stderr = driver.load(valid_path)
        require(loaded is True, "valid load after refusals returned false")
        expected_line = "DREAMBLAST libretro: loaded {0} bytes (scene)".format(
            valid_size)
        require(expected_line in stderr,
                "valid load line: {0!r}".format(stderr))

    report["cases"] = results
    report["limitations"] = limitations
    report["valid_loaded_line"] = expected_line


def disc_seeds(seed):
    """The base seed and the two derived seeds the disc stage may use."""
    return [seed, seed ^ 1, seed ^ 2]


class Controls:
    """Counts planted controls; a control that is skipped or accepts its planted case fails the stage."""

    def __init__(self):
        self.executed = 0

    def must_reject(self, name, accepted):
        self.executed += 1
        require(not accepted, "control accepted its planted case: " + name)


def refused_tokens(stderr):
    return [line[len(REFUSED_PREFIX):].strip() for line in stderr.splitlines()
            if line.startswith(REFUSED_PREFIX)]


def is_disc_loaded(stderr):
    """True for exactly one disc loaded line, no scene line and no refusal."""
    lines = [line for line in stderr.splitlines() if line.startswith(LOADED_PREFIX)]
    return (len(lines) == 1 and LOADED_DISC_PATTERN.fullmatch(lines[0]) is not None
            and not refused_tokens(stderr))


def is_scene_loaded(stderr, length):
    """True for exactly the scene loaded line of the given measured length."""
    lines = [line for line in stderr.splitlines() if line.startswith(LOADED_PREFIX)]
    return (len(lines) == 1 and LOADED_PATTERN.fullmatch(lines[0]) is not None
            and lines[0].split()[3] == str(length) and not refused_tokens(stderr))


def expect_refusal(driver, case, path, token, temporary):
    """Load path, require false, exactly one refused line equal to token, no loaded line and no path."""
    loaded, stderr = driver.load(path)
    require(loaded is False, case + ": retro_load_game returned true")
    found = refused_tokens(stderr)
    require(len(found) == 1, case + ": expected one refused line, got {0}".format(len(found)))
    require(found[0] == token, case + ": token {0!r} != {1!r}".format(found[0], token))
    require(LOADED_PREFIX not in stderr, case + ": emitted a loaded line")
    require(temporary not in stderr, case + ": stderr carries the temporary path")
    require(len(driver.messages) == 1,
            case + ": expected one refusal message, got {0}".format(len(driver.messages)))
    message = driver.messages[0]
    require(message["text"] == "Dreamblast refused: " + token,
            case + ": message {0!r} != {1!r}".format(
                message["text"], "Dreamblast refused: " + token))
    require(message["phase"] == "load_game",
            case + ": refusal message phase " + message["phase"])
    return found[0]


def disc_router_proof(driver, seed, controls, report):
    """The same bytes load as a scene at .bin and are refused as a disc at .gdi; never run as flat code."""
    disc = disc_image.build(seed, "a")
    with tempfile.TemporaryDirectory() as temporary:
        text = disc.files()["disc.gdi"]
        require(len(text) % 2 == 0 and not text.startswith(b"\x7fELF"),
                "router proof: the planted text must be admissible as a flat image")
        flat = os.path.join(temporary, "x.bin")
        with open(flat, "wb") as stream:
            stream.write(text)
        loaded, stderr = driver.load(flat)
        require(loaded is True, "router proof: the .bin copy did not load")
        require(is_scene_loaded(stderr, len(text)), "router proof: the .bin copy has no scene line")
        scene_stderr = stderr

        bare = os.path.join(temporary, "bare")
        os.mkdir(bare)
        planted = os.path.join(bare, "x.gdi")
        with open(planted, "wb") as stream:
            stream.write(text)
        token = expect_refusal(driver, "router proof: .gdi copy", planted,
                               "disc_track_file_unreadable", temporary)
        report["router_gdi_token"] = token

        real = os.path.join(temporary, "real")
        os.mkdir(real)
        base = str(disc.write(real))
        for name in ("disc.gdi", "DISC.GDI", "disc.Gdi"):
            target = os.path.join(real, name)
            if target != base:
                shutil.copyfile(base, target)
            loaded, stderr = driver.load(target)
            require(loaded is True, "router proof: suffix spelling " + name + " did not load")
            require(is_disc_loaded(stderr), "router proof: suffix spelling " + name + " has no disc line")
            require(LOADED_PATTERN.fullmatch(stderr.strip().splitlines()[-1]) is None,
                    "router proof: suffix spelling " + name + " printed the scene line")
            disc_stderr = stderr
        controls.must_reject("scene stderr as disc line", is_disc_loaded(scene_stderr))
        controls.must_reject("disc stderr as scene line", is_scene_loaded(disc_stderr, len(text)))
    report["router_proof"] = "passed"


def disc_other_containers(driver, controls, report):
    seen = []
    with tempfile.TemporaryDirectory() as temporary:
        for suffix in OTHER_DISC_SUFFIXES:
            expect_refusal(driver, "container " + suffix,
                           os.path.join(temporary, "absent." + suffix),
                           "disc_container_unsupported", temporary)
            seen.append(suffix)
        loaded, stderr = driver.load(os.path.join(temporary, "absent.gdi"))
        require(loaded is False, "container control: a missing .gdi loaded")
        found = refused_tokens(stderr)
        controls.must_reject("missing .gdi reports the container refusal",
                             found == ["disc_container_unsupported"])
    require(len(seen) == len(OTHER_DISC_SUFFIXES), "container suffix case skipped")
    report["container_suffixes"] = seen


def disc_fault_matrix(driver, seed, controls, report):
    require(set(FAULT_REASONS) == set(disc_image.FAULTS),
            "fault matrix differs from the generator fault list")
    results = {}
    with tempfile.TemporaryDirectory() as temporary:
        for fault in sorted(FAULT_REASONS):
            directory = os.path.join(temporary, fault)
            os.mkdir(directory)
            built = disc_image.build(seed, disc_image.FAULTS[fault], fault)
            path = str(built.write(directory))
            results[fault] = expect_refusal(driver, "fault " + fault, path,
                                            "disc_" + FAULT_REASONS[fault], temporary)
        require(results, "fault matrix executed no cases")
        wrong = dict(FAULT_REASONS, bad_hardware_id="boot_file_empty")
        mismatch = [name for name in wrong if "disc_" + wrong[name] != results[name]]
        controls.must_reject("wrong mapped reason", not mismatch)
    report["fault_matrix"] = results


def expect_first_frame_return(driver, case):
    frame = last_frame(driver.run_frames(1))
    require(frame is not None, case + ": no frame was presented")
    corner = pixel(frame, 0, 0)
    require(corner == RETURNED_COLOUR,
            case + ": corner pixel {0:#06x} != {1:#06x}".format(corner, RETURNED_COLOUR))


def expect_disc_load(driver, case, path):
    loaded, stderr = driver.load(path)
    require(loaded is True, case + ": load returned false")
    require(is_disc_loaded(stderr), case + ": no disc loaded line")


def disc_quirks(driver, seed, controls, report):
    quirks = {}
    with tempfile.TemporaryDirectory() as temporary:
        # A symlinked track file. This control never skips: the pinned container supports symlinks.
        directory = os.path.join(temporary, "symlink")
        os.mkdir(directory)
        built = disc_image.build(seed, "a")
        path = str(built.write(directory))
        expect_disc_load(driver, "symlink control (untouched disc)", path)
        victim = os.path.join(directory, built.tracks[0]["name"])
        other = os.path.join(directory, built.tracks[1]["name"])
        os.remove(victim)
        try:
            os.symlink(other, victim)
        except (OSError, NotImplementedError, AttributeError):
            raise HarnessError("symlink case could not be created; the control cannot be skipped")
        quirks["symlinked_track"] = expect_refusal(
            driver, "symlinked track", path, "disc_track_file_unreadable", temporary)
        controls.executed += 1

        # A space in a track name (variant b) and the relative-path forms.
        spaced = os.path.join(temporary, "spaced")
        os.mkdir(spaced)
        built_b = disc_image.build(seed, "b")
        require(any(" " in track["name"] for track in built_b.tracks),
                "spaced-name case: the variant has no spaced track name")
        spaced_path = str(built_b.write(spaced))
        expect_disc_load(driver, "spaced track name", spaced_path)
        quirks["spaced_name"] = "loaded"

        previous = os.getcwd()
        try:
            os.chdir(spaced)
            expect_disc_load(driver, "relative path", "disc.gdi")
            expect_disc_load(driver, "dot-relative path", "./disc.gdi")
            loaded, stderr = driver.load("absent.gdi")
            controls.must_reject("relative path to a missing .gdi",
                                 loaded or is_disc_loaded(stderr) or not refused_tokens(stderr))
        finally:
            os.chdir(previous)
        quirks["relative_paths"] = "loaded"

        # Empty and odd-length .gdi text: a disc refusal, never a scene line.
        for name, content in (("empty", b""), ("odd_length", b"\x09\x00\x09")):
            target = os.path.join(temporary, name + ".gdi")
            with open(target, "wb") as stream:
                stream.write(content)
            quirks[name + "_gdi"] = expect_refusal(driver, name + " .gdi", target,
                                                    "disc_gdi_syntax", temporary)
            controls.must_reject(name + " .gdi is not refused as a flat image",
                                 quirks[name + "_gdi"].startswith("image_"))

        # Variants c and d return within the first frame, on three seeds.
        for derived in disc_seeds(seed):
            for variant in ("c", "d"):
                case = "variant {0} seed {1}".format(variant, derived)
                target_dir = os.path.join(temporary, "v{0}{1}".format(variant, derived))
                os.mkdir(target_dir)
                variant_path = str(disc_image.build(derived, variant).write(target_dir))
                expect_disc_load(driver, case, variant_path)
                expect_first_frame_return(driver, case)
        quirks["variants_c_d_seeds"] = disc_seeds(seed)
    report["quirks"] = quirks


def fd_count():
    return len(os.listdir("/proc/self/fd"))


def disc_fd_count(driver, seed, controls, report):
    if not os.path.isdir("/proc/self/fd"):
        raise HarnessError("fd count case needs /proc/self/fd; the control cannot be skipped")
    with tempfile.TemporaryDirectory() as temporary:
        good_dir = os.path.join(temporary, "good")
        fault_dir = os.path.join(temporary, "fault")
        os.mkdir(good_dir)
        os.mkdir(fault_dir)
        good = str(disc_image.build(seed, "a").write(good_dir))
        faulted = str(disc_image.build(seed, "a", "bad_hardware_id").write(fault_dir))
        absent = os.path.join(temporary, "absent.cdi")

        driver.lib.retro_unload_game()
        baseline = fd_count()
        for cycle in range(20):
            leg = cycle % 4
            if leg == 0:
                loaded, stderr = driver.load(good)
                require(loaded is True and is_disc_loaded(stderr), "fd cycle: good disc did not load")
            elif leg == 1:
                loaded, stderr = driver.load(faulted)
                require(loaded is False and refused_tokens(stderr) == ["disc_bad_hardware_id"],
                        "fd cycle: faulted disc was not refused")
            elif leg == 2:
                loaded, stderr = driver.load(absent)
                require(loaded is False and refused_tokens(stderr) == ["disc_container_unsupported"],
                        "fd cycle: container refusal missing")
            else:
                driver.refuse_pixel_format = True
                try:
                    loaded, stderr = driver.load(good)
                finally:
                    driver.refuse_pixel_format = False
                require(loaded is False and refused_tokens(stderr) == ["pixel_format_unsupported"],
                        "fd cycle: pixel format refusal missing")
            driver.lib.retro_unload_game()
        after_cycles = fd_count()
        require(after_cycles == baseline,
                "fd count {0} != baseline {1} after twenty cycles".format(after_cycles, baseline))
        controls.executed += 1

        # A second load over a live session leaves the baseline.
        for _ in range(2):
            loaded, stderr = driver.load(good)
            require(loaded is True, "fd live-session load did not load")
        require(fd_count() > baseline, "fd control: a live disc session holds no descriptor")
        controls.executed += 1
        driver.lib.retro_unload_game()
        after_live = fd_count()
        require(after_live == baseline,
                "fd count {0} != baseline {1} after a second load".format(after_live, baseline))
    report["fd_baseline"] = baseline
    report["fd_cycles"] = 20


def disc_verdict_messages(driver, seed, controls, report):
    """The returned verdict arrives once through ext, then through the legacy call when the probe falls back."""
    disc = disc_image.build(seed, "a")
    expected = "Dreamblast disc returned: serial " + disc.marker.hex()
    with tempfile.TemporaryDirectory() as temporary:
        path = str(disc.write(temporary))

        loaded, _ = driver.load(path)
        require(loaded is True, "verdict: load returned false")
        require(driver.messages == [], "verdict: load emitted a message")
        driver.run_frames(1)
        ext = [message for message in driver.messages if message["kind"] == "ext"]
        require(len(ext) == 1,
                "verdict: expected one ext message, got {0}".format(len(driver.messages)))
        message = ext[0]
        require(message["text"] == expected,
                "verdict: text {0!r} != {1!r}".format(message["text"], expected))
        require(message["level"] == RETRO_LOG_INFO, "verdict: level")
        require(message["target"] == RETRO_MESSAGE_TARGET_ALL, "verdict: target")
        require(message["type"] == RETRO_MESSAGE_TYPE_NOTIFICATION, "verdict: type")
        require(message["progress"] == -1, "verdict: progress")
        require(message["duration"] == 4000, "verdict: duration")
        require(message["priority"] == 3, "verdict: priority")
        driver.run_frames(5)
        require(len(driver.messages) == 1,
                "verdict: a later call emitted another message")
        report["verdict_message"] = message
        controls.executed += 1

        for version in (None, 0):
            driver.message_version = version
            try:
                loaded, _ = driver.load(path)
                require(loaded is True, "verdict legacy {0}: load returned false".format(version))
                driver.run_frames(1)
                legacy = [entry for entry in driver.messages if entry["kind"] == "legacy"]
                require(len(legacy) == 1,
                        "verdict legacy {0}: expected one legacy message, got {1}".format(
                            version, len(driver.messages)))
                require(legacy[0]["text"] == expected,
                        "verdict legacy {0}: text {1!r}".format(version, legacy[0]["text"]))
                require(legacy[0]["frames"] == 240,
                        "verdict legacy {0}: frames".format(version))
                controls.executed += 1
            finally:
                driver.message_version = 1
    report["legacy_message_versions"] = [None, 0]


def disc_frame_contract(driver, disc, expected_serial, case, controls, report):
    """Load one disc, decode its returned frame independently and prove it is stable."""
    count = min(len(expected_serial), FRAME_SERIAL_BYTES)
    with tempfile.TemporaryDirectory() as temporary:
        path = str(disc.write(temporary))
        expect_disc_load(driver, case, path)
        frame = last_frame(driver.run_frames(1))
        require(frame is not None, case + ": no frame was presented")
        require(frame["width"] == FRAME_WIDTH, case + ": width")
        require(frame["height"] == FRAME_HEIGHT, case + ": height")
        require(frame["pitch"] == FRAME_PITCH, case + ": pitch")
        require(frame_values(frame) <= {RETURNED_COLOUR, FRAME_TEXT_COLOUR},
                case + ": the frame carries a colour other than background and text")
        footer = decode_cells(frame, FRAME_FOOTER_X, FRAME_FOOTER_Y, FRAME_FOOTER_SCALE,
                              FRAME_FOOTER_ADVANCE, len(FRAME_FOOTER), RETURNED_COLOUR)
        require(footer == FRAME_FOOTER,
                case + ": footer {0!r} != {1!r}".format(footer, FRAME_FOOTER))

        rows = 0
        digits = ""
        if count == 0:
            words = decode_cells(frame, FRAME_HEX_X, FRAME_HEX_ROW1_Y, FRAME_HEX_SCALE,
                                 FRAME_HEX_ADVANCE, len("NO SERIAL"), RETURNED_COLOUR)
            require(words == "NO SERIAL", case + ": no-serial words {0!r}".format(words))
        else:
            first = min(count, FRAME_HEX_DIGITS // 2)
            digits = decode_cells(frame, FRAME_HEX_X, FRAME_HEX_ROW1_Y, FRAME_HEX_SCALE,
                                  FRAME_HEX_ADVANCE, 2 * first, RETURNED_COLOUR)
            rows = 1
            if count > first:
                digits += decode_cells(frame, FRAME_HEX_X, FRAME_HEX_ROW2_Y,
                                       FRAME_HEX_SCALE, FRAME_HEX_ADVANCE,
                                       2 * (count - first), RETURNED_COLOUR)
                rows = 2
            wanted = expected_serial[:count].hex().upper()
            require(digits == wanted,
                    case + ": hex {0!r} != {1!r}".format(digits, wanted))

        again = last_frame(driver.run_frames(1))
        require(again is not None, case + ": no second frame")
        require(again["data"] == frame["data"],
                case + ": a stable state re-presented a different frame")
        report[case] = {"digits": digits, "rows": rows, "footer": footer}
        return rows


def disc_serial_frames(driver, seed, controls, report):
    """The serial cap is proven from the independent trace: variant c emits far more than the frame shows."""
    row_counts = {}
    for variant in ("a", "c", "d"):
        disc = disc_image.build(seed, variant)
        if variant == "a":
            expected = disc.marker
        elif variant == "c":
            expected, _ = disc_image.expected_trace(disc, disc_image.SCRIPT)
            require(len(expected) > FRAME_SERIAL_BYTES,
                    "variant c serial {0} does not exceed the cap".format(len(expected)))
        else:
            expected, _ = disc_image.g1_expected_trace(disc, disc_image.G1_SCRIPT)
            require(len(expected) > FRAME_SERIAL_BYTES,
                    "variant d serial {0} does not exceed the cap".format(len(expected)))
        case = "frame variant " + variant
        row_counts[variant] = disc_frame_contract(driver, disc, expected, case,
                                                  controls, report)
        report[case]["serial_bytes"] = len(expected)
        controls.executed += 1
    require(len(set(row_counts.values())) == 1,
            "frame text row counts differ across variants: " + repr(row_counts))
    report["frame_rows"] = row_counts

    flipped = with_flipped_pixel(
        last_frame(driver.frames), FRAME_FOOTER_X, FRAME_FOOTER_Y, RETURNED_COLOUR)
    try:
        decode_cells(flipped, FRAME_FOOTER_X, FRAME_FOOTER_Y, FRAME_FOOTER_SCALE,
                     FRAME_FOOTER_ADVANCE, len(FRAME_FOOTER), RETURNED_COLOUR)
    except HarnessError:
        controls.executed += 1
    else:
        raise HarnessError("planted control: the decoder accepted a flipped footer pixel")
    report["decoder_flip_control"] = "refused"


PATCH_NEVER_RETURN = bytes.fromhex("FEAF0900")
PATCH_UNSUPPORTED_OPCODE = bytes.fromhex("00000000")


def patch_boot(disc, directory, first_four_bytes):
    """Write a variant b disc, then overwrite the first four boot-file bytes in its track file."""
    path = str(disc.write(directory))
    needle = disc.boot_file[:64]
    require(len(needle) == 64, "patch: the boot file is shorter than 64 bytes")
    hits = 0
    for name in sorted(os.listdir(directory)):
        target = os.path.join(directory, name)
        if not os.path.isfile(target):
            continue
        with open(target, "rb") as stream:
            data = stream.read()
        at = data.find(needle)
        if at < 0:
            continue
        require(data.find(needle, at + 1) < 0,
                "patch: the boot-file prefix occurs twice in " + name)
        hits += 1
        with open(target, "wb") as stream:
            stream.write(data[:at] + first_four_bytes + data[at + 4:])
    require(hits == 1, "patch: the boot-file prefix occurs in {0} files".format(hits))
    return path


def expect_footer(frame, background, case):
    footer = decode_cells(frame, FRAME_FOOTER_X, FRAME_FOOTER_Y, FRAME_FOOTER_SCALE,
                          FRAME_FOOTER_ADVANCE, len(FRAME_FOOTER), background)
    require(footer == FRAME_FOOTER,
            case + ": footer {0!r} != {1!r}".format(footer, FRAME_FOOTER))


def has_text_above_100(frame):
    """True when any white pixel sits above y = 100, where the verdict word is drawn."""
    for y in range(100):
        for x in range(FRAME_WIDTH):
            if pixel(frame, x, y) == FRAME_TEXT_COLOUR:
                return True
    return False


def terminal_work_gate(run_samples, term_samples):
    """Fail unless running calls burn CPU and terminal calls burn a quarter of it at most."""
    run_median = statistics.median(run_samples)
    term_median = statistics.median(term_samples)
    if run_median <= 0.0002:
        raise HarnessError("cpu_clock_cannot_discriminate")
    if term_median > run_median / 4:
        raise HarnessError(
            "terminal work: median {0:.6f}s > {1:.6f}s".format(term_median, run_median / 4))
    return run_median, term_median


def timed_run(driver):
    """One retro_run after the standard sleep, timed with the process CPU clock."""
    time.sleep(FRAME_SLEEP_SECONDS)
    start = time.process_time()
    driver.lib.retro_run()
    return time.process_time() - start


def disc_stop_case(driver, seed, controls, report):
    """A guest that hits an unsupported opcode stops by name and stays stopped."""
    with tempfile.TemporaryDirectory() as temporary:
        directory = os.path.join(temporary, "unsupported")
        os.mkdir(directory)
        disc = disc_image.build(seed, "b")
        path = patch_boot(disc, directory, PATCH_UNSUPPORTED_OPCODE)
        loaded, _ = driver.load(path)
        require(loaded is True, "stop case: load returned false")
        frame = last_frame(driver.run_frames(1))
        require(frame is not None, "stop case: no frame was presented")
        require(pixel(frame, 0, 0) == STOPPED_COLOUR,
                "stop case: background {0:#06x} != {1:#06x}".format(
                    pixel(frame, 0, 0), STOPPED_COLOUR))
        require(len(driver.messages) == 1,
                "stop case: expected one message, got {0}".format(len(driver.messages)))
        text = driver.messages[0]["text"]
        require(text == "Dreamblast disc stopped: unsupported_opcode",
                "stop case: message {0!r}".format(text))
        expect_footer(frame, STOPPED_COLOUR, "stop case")
        require(has_text_above_100(frame), "stop case: no white pixels above y = 100")
        again = last_frame(driver.run_frames(3))
        require(again is not None and again["data"] == frame["data"],
                "stop case: the frame changed after the stop")
        require(len(driver.messages) == 1, "stop case: a later call emitted another message")
        report["unsupported_opcode_stop"] = text
        controls.executed += 1


def disc_budget_case(driver, seed, controls, report):
    """A guest that never returns is stopped as budget, burns no work afterwards, and reruns after reset."""
    with tempfile.TemporaryDirectory() as temporary:
        directory = os.path.join(temporary, "never-returns")
        os.mkdir(directory)
        disc = disc_image.build(seed, "b")
        path = patch_boot(disc, directory, PATCH_NEVER_RETURN)
        loaded, _ = driver.load(path)
        require(loaded is True, "budget: load returned false")

        run_samples = [timed_run(driver) for _ in range(3)]
        require(len(driver.messages) == 1,
                "budget: expected one message within three calls, got {0}".format(
                    len(driver.messages)))
        require(driver.messages[0]["text"] == "Dreamblast disc stopped: budget",
                "budget: message {0!r}".format(driver.messages[0]["text"]))
        frame = last_frame(driver.frames)
        require(pixel(frame, 0, 0) == STOPPED_COLOUR, "budget: background is not stopped")
        expect_footer(frame, STOPPED_COLOUR, "budget")
        require(has_text_above_100(frame), "budget: no white pixels above y = 100")

        term_samples = [timed_run(driver) for _ in range(20)]
        run_median, term_median = terminal_work_gate(run_samples, term_samples)
        report["terminal_work"] = {"run_seconds": run_median, "terminal_seconds": term_median}
        controls.executed += 1
        require(len(driver.messages) == 1, "budget: a terminal call emitted another message")
        require(last_frame(driver.frames)["data"] == frame["data"],
                "budget: the frame changed after the stop")

        try:
            terminal_work_gate(run_samples, run_samples)
        except HarnessError:
            controls.executed += 1
        else:
            raise HarnessError("planted control: running samples were accepted as terminal")

        driver.lib.retro_reset()
        running = last_frame(driver.run_frames(1))
        require(running is not None and pixel(running, 0, 0) == RUNNING_COLOUR,
                "budget: reset did not present the running frame")
        expect_footer(running, RUNNING_COLOUR, "budget reset")
        driver.run_frames(3)
        require(len(driver.messages) == 2,
                "budget: expected a second message after reset, got {0}".format(
                    len(driver.messages)))
        require(driver.messages[1]["text"] == "Dreamblast disc stopped: budget",
                "budget: second message {0!r}".format(driver.messages[1]["text"]))
        controls.executed += 1


def disc_returned_reset(driver, seed, controls, report):
    """A returned disc returns to running and reaches the same marker again after each reset route."""
    disc = disc_image.build(seed, "a")
    expected = "Dreamblast disc returned: serial " + disc.marker.hex()
    with tempfile.TemporaryDirectory() as temporary:
        path = str(disc.write(temporary))
        loaded, _ = driver.load(path)
        require(loaded is True, "reset case: load returned false")
        driver.run_frames(1)
        require(len(driver.messages) == 1 and driver.messages[0]["text"] == expected,
                "reset case: first returned message")

        driver.lib.retro_reset()
        running = last_frame(driver.run_frames(1))
        require(running is not None and pixel(running, 0, 0) == RUNNING_COLOUR,
                "reset case: retro_reset did not present the running frame")
        expect_footer(running, RUNNING_COLOUR, "reset case")
        driver.run_frames(1)
        require(len(driver.messages) == 2 and driver.messages[1]["text"] == expected,
                "reset case: retro_reset did not reach the marker again")
        frame = last_frame(driver.frames)
        require(pixel(frame, 0, 0) == RETURNED_COLOUR,
                "reset case: the frame did not return to the returned colour")
        controls.executed += 1

        driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_SELECT)
        running = last_frame(driver.run_frames(1))
        driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_SELECT)
        require(running is not None and pixel(running, 0, 0) == RUNNING_COLOUR,
                "reset case: the Select edge did not present the running frame")
        driver.run_frames(1)
        require(len(driver.messages) == 3 and driver.messages[2]["text"] == expected,
                "reset case: the Select edge did not reach the marker again")
        controls.executed += 1

        driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_SELECT)
        driver.run_frames(3)
        driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_SELECT)
        require(len(driver.messages) == 4,
                "reset case: a held Select reset more than once ({0} messages)".format(
                    len(driver.messages)))
        controls.executed += 1
    report["returned_reset_messages"] = len(driver.messages)


def stage_disc(driver, args, report):
    if args.seed == "random":
        seed = int.from_bytes(os.urandom(2), "big")
    else:
        seed = int(args.seed)
    report["seed"] = seed
    report["seeds"] = disc_seeds(seed)
    report["case"] = "returned"

    disc = disc_image.build(seed, "a")
    expected_span = 32768 + len(disc.boot_file) + (len(disc.boot_file) & 1)
    with tempfile.TemporaryDirectory() as temporary:
        gdi_path = os.path.abspath(str(disc.write(temporary)))
        loaded, stderr = driver.load(gdi_path)
        require(loaded is True, "disc load returned false")
        loaded_lines = [line for line in stderr.splitlines()
                        if line.startswith(LOADED_PREFIX)]
        require(len(loaded_lines) == 1,
                "disc load expected one loaded line, got {0} lines".format(
                    len(loaded_lines)))
        require(LOADED_PATTERN.fullmatch(loaded_lines[0]) is None,
                "disc load printed the scene loaded line")
        match = LOADED_DISC_PATTERN.fullmatch(loaded_lines[0])
        require(match is not None, "disc loaded line format: " + loaded_lines[0])
        require(int(match.group(1)) == expected_span,
                "disc loaded span {0} != {1}".format(int(match.group(1)), expected_span))
        report["loaded_line"] = loaded_lines[0]

        frames = driver.run_frames(1)
        frame = last_frame(frames)
        require(frame is not None, "no disc frame was presented")
        require(frame["width"] == FRAME_WIDTH, "disc frame width")
        require(frame["height"] == FRAME_HEIGHT, "disc frame height")
        require(frame["pitch"] == FRAME_PITCH, "disc frame pitch")
        corner = pixel(frame, 0, 0)
        require(corner == RETURNED_COLOUR,
                "disc corner pixel {0:#06x} != {1:#06x}".format(corner, RETURNED_COLOUR))
        report["corner_pixel"] = corner
        report["expected_span"] = expected_span
    report["frames"] = len(driver.frames)

    controls = Controls()
    disc_verdict_messages(driver, seed, controls, report)
    disc_stop_case(driver, seed, controls, report)
    disc_budget_case(driver, seed, controls, report)
    disc_returned_reset(driver, seed, controls, report)
    disc_serial_frames(driver, seed, controls, report)
    disc_router_proof(driver, seed, controls, report)
    disc_other_containers(driver, controls, report)
    disc_fault_matrix(driver, seed, controls, report)
    disc_quirks(driver, seed, controls, report)
    disc_fd_count(driver, seed, controls, report)
    report["controls_executed"] = controls.executed
    require(controls.executed > 0, "disc stage executed no controls")


def probe_value(frame):
    return pixel(frame, PROBE_X, PROBE_Y)


def press_visible_in_same_call(driver, joypad_id, bit):
    """Settle neutral, press, and report whether ONE call already shows the press."""
    driver.pressed.clear()
    settle = last_frame(driver.run_frames(1))
    require(settle is not None and probe_value(settle) == PROBE_NEUTRAL,
            "same-call: the settle call is not neutral")
    driver.pressed.add(joypad_id)
    frame = last_frame(driver.run_frames(1))
    require(frame is not None, "same-call: no press frame")
    return probe_value(frame) == ((~bit) & 0xFFFF)


def release_visible_in_next_call(driver, joypad_id, bit):
    """Press for one call, release, and report whether the next call is neutral."""
    driver.pressed.add(joypad_id)
    pressed = last_frame(driver.run_frames(1))
    require(pressed is not None and probe_value(pressed) == ((~bit) & 0xFFFF),
            "same-call: the press call did not show the press")
    driver.pressed.discard(joypad_id)
    frame = last_frame(driver.run_frames(1))
    require(frame is not None, "same-call: no release frame")
    return probe_value(frame) == PROBE_NEUTRAL


ZERO_SLICE_GAP_SECONDS = 0.010
# Pinned from the module before the input latch: the scripted sleeping-call
# sequence must present identical frames after the latch lands.
SCENE_FRAME_IDENTITY_SHA256 = "6c8e40f57c6594868995230539b1b91184546da10e4da2631996b94143f66f60"

# A fixed scripted sequence of sleeping calls over the motion card: two neutral,
# A, neutral, Up for three calls, neutral, Start, neutral, A plus Right twice,
# two neutral. Its digest is pinned from the module before the input latch.
FRAME_IDENTITY_SEQUENCE = (
    (),
    (),
    (RETRO_DEVICE_ID_JOYPAD_A,),
    (),
    (RETRO_DEVICE_ID_JOYPAD_UP,),
    (RETRO_DEVICE_ID_JOYPAD_UP,),
    (RETRO_DEVICE_ID_JOYPAD_UP,),
    (),
    (RETRO_DEVICE_ID_JOYPAD_START,),
    (),
    (RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_RIGHT),
    (RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_RIGHT),
    (),
    (),
)


def neutral_after_check(driver):
    """The call after a delivered tap must show neutral; a held or stuck press fails."""
    frame = last_frame(driver.run_frames(1))
    require(frame is not None and probe_value(frame) == PROBE_NEUTRAL,
            "zero-slice tap: the press was still visible after delivery")


def tap_through_zero_slice_calls(driver, joypad_id, bit):
    """Press and release inside zero-slice calls; return whether the next sleeping call shows the press."""
    value = (~bit) & 0xFFFF
    for _ in range(5):
        driver.pressed.clear()
        # A retried attempt can inherit a press latched by an invalid gap; one
        # sleeping call drains it before the settle check.
        driver.run_calls(1, sleep=True)
        settle = last_frame(driver.run_calls(1, sleep=True)[0])
        require(settle is not None and probe_value(settle) == PROBE_NEUTRAL,
                "zero-slice tap: the settle call is not neutral")
        driver.pressed.add(joypad_id)
        press_frames, press_gaps = driver.run_calls(1, sleep=False)
        driver.pressed.discard(joypad_id)
        release_frames, release_gaps = driver.run_calls(1, sleep=False)
        if any(gap >= ZERO_SLICE_GAP_SECONDS for gap in press_gaps + release_gaps):
            continue
        press_frame = last_frame(press_frames)
        release_frame = last_frame(release_frames)
        if press_frame is None or release_frame is None:
            continue
        if press_frame["data"] != settle["data"] or release_frame["data"] != settle["data"]:
            continue
        delivered_frame = last_frame(driver.run_calls(1, sleep=True)[0])
        delivered = delivered_frame is not None and probe_value(delivered_frame) == value
        neutral_after_check(driver)
        return delivered
    raise HarnessError("host too loaded to hold a zero-slice call")


def sequence_digest(driver, sequence):
    """SHA-256 over each presented frame prefixed by its call index."""
    digest = hashlib.sha256()
    for index, buttons in enumerate(sequence):
        driver.pressed.clear()
        driver.pressed.update(buttons)
        frame = last_frame(driver.run_frames(1))
        require(frame is not None, "frame identity: no frame at step " + str(index))
        digest.update(index.to_bytes(4, "little"))
        digest.update(frame["data"])
    driver.pressed.clear()
    return digest.hexdigest()


def changed_sequence(sequence):
    changed = list(sequence)
    changed[3] = (RETRO_DEVICE_ID_JOYPAD_B,)
    return tuple(changed)


def bar_positions(driver, count):
    """Collect count bar positions, skipping a dupe frame the core may present."""
    positions = []
    for _ in range(count + 2):
        if len(positions) >= count:
            break
        frame = last_frame(driver.run_frames(1))
        if frame is None:
            continue
        position = bar_position(frame)
        if position is not None:
            positions.append(position)
    return positions


def first_output_frame(driver, attempts=2):
    """The first frame with data among attempts calls, skipping a dupe presentation."""
    for _ in range(attempts):
        frame = last_frame(driver.run_frames(1))
        if frame is not None:
            return frame
    return None


def select_once_per_press(positions, reset_position):
    """A held press resets once: the first position is the reset one, the rest strictly advance."""
    require(len(positions) >= 5, "select: fewer than five positions")
    require(positions[0] == reset_position,
            "select: first post-press position {0} != reset position {1}".format(
                positions[0], reset_position))
    for before, after in zip(positions, positions[1:]):
        require(after > before,
                "select: the bar did not advance after the reset ({0} then {1})".format(
                    before, after))


def select_tap_zero_slice(driver, reset_position):
    """Press and release inside zero-slice calls; the next sleeping call is the post-reset frame."""
    for _ in range(5):
        driver.pressed.clear()
        driver.run_calls(1, sleep=True)
        driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_SELECT)
        _, press_gaps = driver.run_calls(1, sleep=False)
        driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_SELECT)
        _, release_gaps = driver.run_calls(1, sleep=False)
        if any(gap >= ZERO_SLICE_GAP_SECONDS for gap in press_gaps + release_gaps):
            continue
        frame = None
        for _ in range(2):
            candidate = last_frame(driver.run_calls(1, sleep=True)[0])
            if candidate is not None:
                frame = candidate
                break
        if frame is not None and bar_position(frame) == reset_position:
            return True
    raise HarnessError("host too loaded to hold a zero-slice call")


def stage_input(driver, args, report):
    require(args.image is not None, "input stage requires --image")
    image_path = os.path.abspath(args.image)

    probe_cases = [
        (RETRO_DEVICE_ID_JOYPAD_B, 0x0002),
        (RETRO_DEVICE_ID_JOYPAD_Y, 0x0200),
        (RETRO_DEVICE_ID_JOYPAD_START, 0x0008),
        (RETRO_DEVICE_ID_JOYPAD_UP, 0x0010),
        (RETRO_DEVICE_ID_JOYPAD_DOWN, 0x0020),
        (RETRO_DEVICE_ID_JOYPAD_LEFT, 0x0040),
        (RETRO_DEVICE_ID_JOYPAD_RIGHT, 0x0080),
        (RETRO_DEVICE_ID_JOYPAD_X, 0x0400),
        (RETRO_DEVICE_ID_JOYPAD_A, 0x0004),
    ]
    results = []
    for joypad_id, bit in probe_cases:
        driver.pressed.clear()
        loaded, _ = driver.load(image_path)
        require(loaded is True, "input reload returned false")
        driver.pressed.add(joypad_id)
        frame = last_frame(driver.run_frames(3))
        require(frame is not None, "no probe frame for id " + str(joypad_id))
        probe = pixel(frame, 0, 238)
        expected = (~bit) & 0xFFFF
        require(probe == expected,
                "probe for id {0}: {1} != {2}".format(joypad_id, probe, expected))
        results.append({"button": joypad_id, "expected": expected, "actual": probe})

    for joypad_id in (RETRO_DEVICE_ID_JOYPAD_L, RETRO_DEVICE_ID_JOYPAD_R):
        driver.pressed.clear()
        loaded, _ = driver.load(image_path)
        require(loaded is True, "out-of-mask reload returned false")
        driver.pressed.add(joypad_id)
        frame = last_frame(driver.run_frames(3))
        require(frame is not None, "no probe frame for out-of-mask id")
        probe = pixel(frame, 0, 238)
        require(probe == PROBE_NEUTRAL,
                "out-of-mask button id {0} was submitted".format(joypad_id))
        results.append({
            "button": joypad_id, "expected": PROBE_NEUTRAL, "actual": probe,
        })

    driver.pressed.clear()
    loaded, _ = driver.load(image_path)
    require(loaded is True, "select reload returned false")
    initial_prefix = []
    for frame in driver.run_frames(6):
        if frame["data"] is not None and len(initial_prefix) < 6:
            position = bar_position(frame)
            if position is not None:
                initial_prefix.append(position)
    require(initial_prefix, "no initial bar")
    driver.run_frames(4)
    before_frame = last_frame(driver.run_frames(1))
    require(before_frame is not None, "no pre-reset frame")
    before = bar_position(before_frame)
    require(before is not None, "no pre-reset bar")
    require(before != initial_prefix[0],
            "the bar did not move away from the start before SELECT")
    driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_SELECT)
    after_frame = next((frame for frame in driver.run_frames(2)
                        if frame["data"] is not None), None)
    driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_SELECT)
    require(after_frame is not None, "no post-reset frame")
    after = bar_position(after_frame)
    require(after == initial_prefix[0],
            "SELECT did not replay the bar from the initial sequence")
    results.append({"select_initial_prefix": initial_prefix,
                    "select_before": before, "select_after": after})

    same_call_cases = []
    late_controls_executed = 0
    for joypad_id, bit in ((RETRO_DEVICE_ID_JOYPAD_A, 0x0004),
                           (RETRO_DEVICE_ID_JOYPAD_UP, 0x0010)):
        driver.pressed.clear()
        loaded, _ = driver.load(image_path)
        require(loaded is True, "same-call reload returned false")
        driver.state_mode = "current"
        require(press_visible_in_same_call(driver, joypad_id, bit),
                "same-call: the press was not visible for id " + str(joypad_id))
        require(release_visible_in_next_call(driver, joypad_id, bit),
                "same-call: the release was not visible for id " + str(joypad_id))
        same_call_cases.append(joypad_id)

        driver.pressed.clear()
        loaded, _ = driver.load(image_path)
        require(loaded is True, "planted-late reload returned false")
        driver.state_mode = "lagged"
        try:
            visible = press_visible_in_same_call(driver, joypad_id, bit)
        finally:
            driver.state_mode = "current"
            driver.pressed.clear()
        require(not visible,
                "planted-late control: the lagged callback showed the press in the same call")
        late_controls_executed += 1

    require(same_call_cases, "same-call: no case executed")
    require(late_controls_executed >= 2,
            "same-call: fewer than two planted-late controls executed")
    report["late_input"] = "refuted"
    report["same_call_cases"] = same_call_cases
    report["late_controls_executed"] = late_controls_executed

    driver.pressed.clear()
    loaded, _ = driver.load(image_path)
    require(loaded is True, "frame identity reload returned false")
    digest = sequence_digest(driver, FRAME_IDENTITY_SEQUENCE)
    loaded, _ = driver.load(image_path)
    require(loaded is True, "frame identity control reload returned false")
    require(sequence_digest(driver, changed_sequence(FRAME_IDENTITY_SEQUENCE)) != digest,
            "planted control: a one-step-changed sequence produced the same digest")
    if SCENE_FRAME_IDENTITY_SHA256 is not None:
        require(digest == SCENE_FRAME_IDENTITY_SHA256, "frame_identity_changed")
        report["frame_identity"] = "equal"
    else:
        report["frame_identity"] = "unpinned"
    report["frame_identity_digest"] = digest

    driver.pressed.clear()
    loaded, _ = driver.load(image_path)
    require(loaded is True, "zero-slice tap reload returned false")
    tap_cases = []
    for joypad_id, bit in ((RETRO_DEVICE_ID_JOYPAD_A, 0x0004),
                           (RETRO_DEVICE_ID_JOYPAD_UP, 0x0010)):
        if not tap_through_zero_slice_calls(driver, joypad_id, bit):
            raise HarnessError("zero_slice_tap_lost")
        tap_cases.append(joypad_id)
    require(tap_cases, "zero-slice tap: no case executed")

    tap_controls = 0
    driver.pressed.clear()
    loaded, _ = driver.load(image_path)
    require(loaded is True, "wrong-button reload returned false")
    require(not tap_through_zero_slice_calls(driver, RETRO_DEVICE_ID_JOYPAD_A, 0x0010),
            "planted control: a wrong-button expectation saw the tap")
    tap_controls += 1

    driver.pressed.clear()
    loaded, _ = driver.load(image_path)
    require(loaded is True, "held-press reload returned false")
    driver.run_frames(1)
    driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_A)
    driver.run_frames(1)
    try:
        neutral_after_check(driver)
    except HarnessError:
        tap_controls += 1
    else:
        raise HarnessError("planted control: a held press passed the neutral-after check")
    driver.pressed.clear()
    report["zero_slice_tap"] = "delivered"
    report["zero_slice_tap_controls"] = tap_controls


    driver.pressed.clear()
    loaded, _ = driver.load(image_path)
    require(loaded is True, "select examination reload returned false")
    first = first_output_frame(driver)
    reset_position = bar_position(first) if first is not None else None
    require(reset_position is not None, "select examination: no first bar position")
    driver.run_frames(3)
    driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_SELECT)
    held_positions = bar_positions(driver, 5)
    driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_SELECT)
    select_once_per_press(held_positions, reset_position)

    driver.run_frames(1)
    driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_SELECT)
    second = first_output_frame(driver)
    driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_SELECT)
    require(second is not None and bar_position(second) == reset_position,
            "select: a second press did not reset again")

    driver.run_frames(3)
    driver.lib.retro_reset()
    parity = first_output_frame(driver)
    require(parity is not None and bar_position(parity) == reset_position,
            "retro_reset did not reach the Select reset position")
    report["retro_reset_parity"] = "equal"

    require(select_tap_zero_slice(driver, reset_position),
            "select tap: the zero-slice tap did not reset")
    report["select_tap_zero_slice"] = "once"

    select_controls = 1
    driver.pressed.clear()
    loaded, _ = driver.load(image_path)
    require(loaded is True, "pulsing-select reload returned false")
    first = first_output_frame(driver)
    pulsing_reset = bar_position(first) if first is not None else None
    require(pulsing_reset is not None, "pulsing select: no first bar position")
    pulsing = []
    for index in range(6):
        if index % 2 == 0:
            driver.pressed.add(RETRO_DEVICE_ID_JOYPAD_SELECT)
        else:
            driver.pressed.discard(RETRO_DEVICE_ID_JOYPAD_SELECT)
        frame = first_output_frame(driver)
        require(frame is not None, "pulsing select: no frame at step " + str(index))
        pulsing.append(bar_position(frame))
    driver.pressed.clear()
    try:
        select_once_per_press(pulsing, pulsing_reset)
    except HarnessError:
        select_controls += 1
    else:
        raise HarnessError("planted control: a pulsing Select satisfied once-per-press")
    report["select_edge"] = "once_per_press"
    report["select_controls"] = select_controls
    report["select_positions"] = held_positions

    report["probe_cases"] = results


def stage_budget_gate(elapsed, budget):
    """Fail by name when a stage runs past its measured budget."""
    if elapsed > budget:
        raise HarnessError("stage_over_budget")


def budget_control(budget):
    """The planted budget control: an elapsed time above the budget must be refused."""
    try:
        stage_budget_gate(budget + 1.0, budget)
    except HarnessError as error:
        require(str(error) == "stage_over_budget", "budget control: " + str(error))
        return "refused"
    raise HarnessError("budget control accepted an elapsed time over the budget")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", required=True, help="path to dreamblast_libretro.so")
    parser.add_argument("--image", help="content image path")
    parser.add_argument("--stage", required=True,
                        choices=["abi", "run", "admission", "input", "disc"])
    parser.add_argument("--seed", default=str(DEFAULT_DISC_SEED),
                        help="disc stage seed: an integer or the word random")
    parser.add_argument("--expect", choices=["interactive", "motion"])
    parser.add_argument("--info", help="path to dreamblast_libretro.info")
    parser.add_argument("--budget-seconds", type=float, default=120.0,
                        help="wall-second budget for one stage (default 120)")
    args = parser.parse_args(argv)

    report = {
        "schema": 1,
        "stage": args.stage,
        "expect": args.expect,
    }
    try:
        driver = Driver(os.path.abspath(args.core))
        driver.lib.retro_init()
        report["budget_seconds"] = args.budget_seconds
        report["budget_control"] = budget_control(args.budget_seconds)
        started = time.monotonic()
        try:
            if args.stage == "abi":
                stage_abi(driver, args, report)
            elif args.stage == "run":
                stage_run(driver, args, report)
            elif args.stage == "admission":
                stage_admission(driver, args, report)
            elif args.stage == "disc":
                stage_disc(driver, args, report)
            else:
                stage_input(driver, args, report)
        finally:
            elapsed = time.monotonic() - started
            report["elapsed_seconds"] = round(elapsed, 3)
        stage_budget_gate(elapsed, args.budget_seconds)
        driver.lib.retro_deinit()
        report["status"] = "passed"
        print(json.dumps(report, sort_keys=True))
        return 0
    except HarnessError as error:
        report["status"] = "failed"
        report["failure"] = str(error)
        print(json.dumps(report, sort_keys=True))
        return 1
    except Exception as error:  # noqa: BLE001 - name the failure, never a traceback
        report["status"] = "failed"
        report["failure"] = "{0}: {1}".format(type(error).__name__, error)
        print(json.dumps(report, sort_keys=True))
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
