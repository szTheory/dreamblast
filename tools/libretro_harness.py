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
RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL = 8
RETRO_ENVIRONMENT_SET_PIXEL_FORMAT = 10
RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS = 11

RETRO_PIXEL_FORMAT_RGB565 = 2

FRAME_WIDTH = 320
FRAME_HEIGHT = 240
FRAME_PITCH = 640

NEUTRAL_COLOUR = 0x07E0
PRESSED_COLOUR = 0xF800
MARKER_VALUE = 0x7E57
PROBE_NEUTRAL = 0xFFFF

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
_VERIFICATION = runpy.run_path(os.path.join(_ROOT, "tools", "verification.py"))
DISPLAY_VERSION = _VERIFICATION["project_version"](_ROOT) + "-prerelease"

EXPECTED_SYSTEM_INFO = {
    "library_name": b"Dreamblast",
    "library_version": DISPLAY_VERSION.encode("ascii"),
    "valid_extensions": b"bin|BIN",
    "need_fullpath": True,
    "block_extract": True,
}

EXPECTED_INFO = {
    "display_name": "Dreamblast (Direct-Load Scene)",
    "categories": "Emulator",
    "corename": "Dreamblast",
    "supported_extensions": "bin|BIN",
    "license": "Apache-2.0",
    "permissions": "",
    "display_version": DISPLAY_VERSION,
    "manufacturer": "Dreamblast",
    "systemname": "Dreamblast Direct-Load",
    "systemid": "dreamblast",
    "supports_no_game": "false",
    "needs_fullpath": "true",
    "authors": "Dreamblast contributors",
    "notes": "Direct-load scene profile only; no retail Dreamcast boot, disc or rendering claim.",
}

REFUSED_PREFIX = "DREAMBLAST libretro: refused "
LOADED_PREFIX = "DREAMBLAST libretro: loaded "
LOADED_PATTERN = re.compile(r"^DREAMBLAST libretro: loaded (\d+) bytes \(scene\)$")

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
        self.phase = "setup"
        self.descriptors = None
        self.can_dupe = False
        self.pixel_format = None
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
            value = ctypes.cast(data, ctypes.POINTER(ctypes.c_int))[0]
            self.pixel_format = value
            self.env_log.append((self.phase, command, value))
            return True
        if command == RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
            self.descriptors = self._read_descriptors(data)
            self.env_log.append((self.phase, command, len(self.descriptors)))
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
        return None

    def _state(self, port, device, index, identifier):
        if (port == 0 and device == RETRO_DEVICE_JOYPAD and index == 0
                and identifier in self.pressed):
            return 1
        return 0

    def run_frames(self, count):
        start = len(self.frames)
        for _ in range(count):
            time.sleep(FRAME_SLEEP_SECONDS)
            self.lib.retro_run()
        return self.frames[start:]

    def load(self, path):
        game = make_game_info(path)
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
        disc = os.path.join(temporary, "disc.gdi")
        with open(disc, "wb") as stream:
            stream.write(b"\x09\x00")
        cases.append(("disc_container_unsupported", disc,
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

    report["probe_cases"] = results


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core", required=True, help="path to dreamblast_libretro.so")
    parser.add_argument("--image", help="content image path")
    parser.add_argument("--stage", required=True,
                        choices=["abi", "run", "admission", "input"])
    parser.add_argument("--expect", choices=["interactive", "motion"])
    parser.add_argument("--info", help="path to dreamblast_libretro.info")
    args = parser.parse_args(argv)

    report = {
        "schema": 1,
        "stage": args.stage,
        "expect": args.expect,
    }
    try:
        driver = Driver(os.path.abspath(args.core))
        driver.lib.retro_init()
        if args.stage == "abi":
            stage_abi(driver, args, report)
        elif args.stage == "run":
            stage_run(driver, args, report)
        elif args.stage == "admission":
            stage_admission(driver, args, report)
        else:
            stage_input(driver, args, report)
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
