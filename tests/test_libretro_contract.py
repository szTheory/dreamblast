#!/usr/bin/env python3
"""Host-agnostic contract for the libretro ES-DE systems and the adapter shape.

Runs on macOS and Linux, reads files only and writes nothing inside the
repository. Each planted control mutates a temporary copy and proves that the
same check function used on the real files raises. The final line names the
control count; zero executed controls is an error.
"""

import ast
import hashlib
import re
import sys
from pathlib import Path
import xml.etree.ElementTree as ET

if not __debug__:
    raise SystemExit("test_libretro_contract must run without -O")

ROOT = Path(__file__).resolve().parent.parent
SCENE_XML = ROOT / "tools/libretro/es_systems.xml"
DISC_XML = ROOT / "tools/libretro/es_systems_disc.xml"
ADAPTER = ROOT / "tools/libretro/dreamblast_libretro.c"
ADAPTER_CMAKE = ROOT / "tools/libretro/CMakeLists.txt"
BUNDLE = ROOT / "tools/libretro/bundle.sh"
LANE = ROOT / "tools/check_libretro.py"
PACKAGE = ROOT / "tools/check_package.py"
README = ROOT / "README.md"
BOOT_SCOPE = ROOT / "docs/player/BOOT-SCOPE.md"
VERIFICATION = ROOT / "docs/verification.md"
RUNBOOK = ROOT / "tools/libretro/RUNBOOK.md"
INFO = ROOT / "tools/libretro/dreamblast_libretro.info"
HARNESS = ROOT / "tools/libretro_harness.py"
DISC_HEADER = ROOT / "disc/dreamblast_disc.h"
SCOPE_SENTENCE = (
    "The libretro core boots a generated synthetic .gdi disc to a host-drawn "
    "status frame with no guest video and runs no retail game; the standalone "
    "player refuses disc images."
)
SCOPE_DOCUMENTS = (README, BOOT_SCOPE, VERIFICATION)
TEXT_DOCUMENTS = SCOPE_DOCUMENTS + (RUNBOOK, INFO, ADAPTER, HARNESS, LANE, PACKAGE)
SCENE_SHA256 = "8c7b2c7fd6b8704ca6cbfed6de1da39eb48345f26d781d7df3c868c4e85d6ffb"
RETROARCH_COMMAND = "%EMULATOR_RETROARCH% -L %CORE_RETROARCH%/dreamblast_libretro.so %ROM%"
EXPECTED_CONTROLS = 31
DISC_FORBIDDEN = (".bin", ".raw", ".iso", ".cdi", ".chd", ".cue")

failures = []
controls = 0


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def system_fields(data):
    """One system from XML bytes, with the fields the packaged ES-DE files carry."""
    root = ET.fromstring(data)
    systems = root.findall("system") if root.tag == "systemList" else [root]
    require(len(systems) == 1, "not exactly one system")

    def child(name):
        element = systems[0].find(name)
        return element.text.strip() if element is not None and element.text else None

    return {name: child(name) for name in
            ("name", "fullname", "path", "extension", "command", "platform")}


def check_scene_digest(data):
    require(hashlib.sha256(data).hexdigest() == SCENE_SHA256,
            "the scene system file differs from the pinned bytes")


def check_disc_system(data):
    fields = system_fields(data)
    require(fields["name"] == "dreamblast-disc-libretro", "disc system name")
    require(fields["fullname"] == "Dreamblast Disc (RetroArch)", "disc system fullname")
    require(fields["path"] == "%ROMPATH%/dreamblast-disc", "disc system path")
    require(fields["extension"] == ".gdi .GDI", "disc system extension")
    require(fields["command"] == RETROARCH_COMMAND, "disc system command")
    require(fields["platform"] is None, "the disc system carries a platform hint")


def check_extensions(scene_data, disc_data):
    scene = system_fields(scene_data)["extension"].lower()
    disc = system_fields(disc_data)["extension"].lower()
    require(".gdi" not in scene, "the scene system lists .gdi")
    require(disc == ".gdi .gdi", "the disc extension is not exactly .gdi .GDI")
    for extension in DISC_FORBIDDEN:
        require(extension not in disc, "the disc system lists " + extension)


def check_identity(scene_data, disc_data):
    scene = system_fields(scene_data)
    disc = system_fields(disc_data)
    require(scene_data != disc_data, "the two system files are identical")
    require(scene["name"] != disc["name"], "the two systems share a name")
    require(scene["path"] != disc["path"], "the two systems share a ROM path")
    require(scene["command"] == disc["command"], "the systems use different commands")
    require(scene["platform"] is None and disc["platform"] is None,
            "a system carries a platform hint")


def strip_c_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def strip_cmake_comments(text):
    return "\n".join(line.split("#", 1)[0] for line in text.splitlines())


def check_adapter(adapter_text, cmake_text):
    source = strip_c_comments(adapter_text.decode("utf-8", "replace"))
    require(source.count("dbdisc_attach(") == 1, "dbdisc_attach is not called exactly once")
    require(source.count("dbdisc_open(") == 1, "dbdisc_open is not called exactly once")
    require("db_set_sector_reader" not in source, "the adapter sets a sector reader")
    require("dbdisc_layout" not in source, "the adapter reads the disc layout")
    cmake = strip_cmake_comments(cmake_text.decode("utf-8", "replace"))
    for command in re.findall(r"target_link_libraries\([^)]*\)", cmake):
        require("dreamblast_disc" not in command,
                "the module links the installed disc archive")
    for source_name in ("disc/boot.c", "disc/gdi.c", "disc/iso9660.c"):
        require(source_name in cmake, "the disc sources are not listed: " + source_name)
    require("POSITION_INDEPENDENT_CODE ON" in cmake,
            "the private copy is not position independent")
    start = source.index("retro_load_game")
    body = source[start:].lower()
    require("gdi" in body and "admit_image(" in body, "the loader path is not visible")
    require(body.index("gdi") < body.index("admit_image("),
            "the suffix classifier does not precede the flat admission call")


def adapter_group(adapter, cmake):
    check_adapter(adapter, cmake)
    refused("adapter-sector-reader", lambda: check_adapter(
        replaced(adapter, b"static int path_kind(",
                 b"static void extra(void) { db_set_sector_reader(0, 0, 0, 0); }\nstatic int path_kind("),
        cmake))
    refused("adapter-removed-attach", lambda: check_adapter(
        replaced(adapter, b"dbdisc_attach(", b"dbdisc_attach_removed("), cmake))
    refused("adapter-installed-archive-link", lambda: check_adapter(
        adapter, cmake + b"\ntarget_link_libraries(dreamblast_libretro PRIVATE dreamblast_disc)\n"))
    refused("adapter-classifier-order", lambda: check_adapter(
        replaced(adapter, b"RETRO_API bool retro_load_game(const struct retro_game_info *game) {",
                 b"RETRO_API bool retro_load_game(const struct retro_game_info *game) { admit_image(game->path, NULL);"),
        cmake))


def member_sets(bundle_text, lane_text, package_text):
    """The member names from the bundle script, the lane checker and the package checker."""
    bundle_match = re.search(r"^MEMBERS='([^']*)'$", bundle_text.decode("utf-8"), re.M)
    require(bundle_match is not None, "the bundle member line is missing")
    lane_match = re.search(r"^MEMBERS = \((.*?)\n\)", lane_text.decode("utf-8"), re.S | re.M)
    require(lane_match is not None, "the lane member tuple is missing")
    package_match = re.search(r"^LIBRETRO_MEMBERS = frozenset\(\((.*?)\n\)\)",
                              package_text.decode("utf-8"), re.S | re.M)
    require(package_match is not None, "the package member set is missing")
    return (set(bundle_match.group(1).split()),
            set(ast.literal_eval("(" + lane_match.group(1) + ")")),
            set(ast.literal_eval("(" + package_match.group(1) + ")")))


def check_members(bundle_text, lane_text, package_text):
    bundle, lane, package = member_sets(bundle_text, lane_text, package_text)
    require(bundle == lane, "the bundle and lane member sets differ")
    require(bundle == package, "the bundle and package member sets differ")
    require("es_systems.xml" in bundle, "the scene system is missing")
    require("es_systems_disc.xml" in bundle, "the disc system is missing")


def members_group(bundle, lane, package):
    check_members(bundle, lane, package)
    refused("members-disc-system-missing", lambda: check_members(
        replaced(bundle, b" es_systems_disc.xml", b""), lane, package))
    refused("members-extra-entry", lambda: check_members(
        bundle, replaced(lane, b'    "es_systems.xml",',
                         b'    "es_systems.xml",\n    "extra.txt",'), package))


def text_fragment(*pieces):
    return "".join(pieces)


STALE_FRAGMENTS = (
    ("refuse-disc-files",
     re.compile(text_fragment("refu", "ses? disc fi", "les"))),
    ("not-load-discs", text_fragment("not lo", "ad di", "scs")),
    ("same-limits", text_fragment("core has the sa", "me lim", "its")),
    ("player-and-core-unsupported",
     text_fragment("The player and the libretro core do not sup", "port")),
    ("open-disc-images", text_fragment("open disc ima", "ges or run ga", "mes")),
    ("scene-only-claim", text_fragment("boot, di", "sc, audio or rendering cl", "aim")),
    ("disc-rendering-claim", text_fragment("boot, di", "sc or rendering cl", "aim")),
    ("no-retail-boot-disc-access", text_fragment("no retail bo", "ot, disc acc", "ess")),
    ("disc-access-pvr", text_fragment("disc acc", "ess, PV", "R")),
    ("only-scene-frame", text_fragment("presents only the direct-load sc", "ene fr", "ame")),
    ("scene-profile-core", text_fragment("core for the direct-load sc", "ene prof", "ile")),
    ("scene-profile-only", text_fragment("direct-load scene prof", "ile only")),
    ("direct-load-scene-only", text_fragment("direct-load sc", "ene only")),
)
STALE_SENTENCE = ("The player and the core " + "refu" + "se disc fi" + "les.")


def normalize_text(text):
    return re.sub(r"\s+", " ", text).strip()


def text_problems(documents):
    problems = []
    for path, text in documents.items():
        flat = normalize_text(text)
        for label, fragment in STALE_FRAGMENTS:
            hit = (fragment.search(flat) is not None
                   if hasattr(fragment, "search") else fragment in flat)
            if hit:
                problems.append(path.name + ": " + label)
    return problems


def check_texts(documents):
    require(len(documents) == 9, "the scan set must hold exactly nine files")
    for path in documents:
        require("docs/releases" not in path.as_posix(), "released notes are never scanned")
    problems = text_problems(documents)
    for path in SCOPE_DOCUMENTS:
        if normalize_text(SCOPE_SENTENCE) not in normalize_text(documents[path]):
            problems.append(path.name + ": scope-sentence")
    require(not problems, "stale or missing text: " + ", ".join(problems))


def with_text(documents, path, text):
    changed = dict(documents)
    changed[path] = text
    return changed


def text_group(documents):
    check_texts(documents)
    for path, text in documents.items():
        refused("stale-sentence-" + path.name, lambda path=path, text=text: check_texts(
            with_text(documents, path, text + "\n" + STALE_SENTENCE + "\n")))
    for path in SCOPE_DOCUMENTS:
        text = documents[path]
        refused("scope-removed-" + path.name, lambda path=path, text=text: check_texts(
            with_text(documents, path, text.replace(SCOPE_SENTENCE, ""))))
    changed = SCOPE_SENTENCE.replace("no retail game", "no retail games")
    require(changed != SCOPE_SENTENCE, "the word-change control did not change a word")
    refused("scope-one-word-changed", lambda: check_texts(
        with_text(documents, README, documents[README].replace(SCOPE_SENTENCE, changed))))


def reason_names(header_text):
    source = strip_c_comments(header_text.decode("utf-8", "replace"))
    match = re.search(r"enum dbdisc_reason\s*\{(.*?)\}", source, re.S)
    require(match is not None, "the reason enum is missing")
    names = [name for name in re.findall(r"\bDBDISC_([A-Z0-9_]+)\b", match.group(1))
             if name != "NONE"]
    require(names, "the reason enum is empty")
    return [name.lower() for name in names]


def adapter_tokens(adapter_text):
    source = strip_c_comments(adapter_text.decode("utf-8", "replace"))
    emitted = set(re.findall(r'emit_refused\("([a-z0-9_]+)"\)', source))
    returned = set(re.findall(r'return "((?:image|elf)_[a-z_]+|load_failed)"', source))
    return emitted | returned


def runbook_tokens(runbook_text):
    text = runbook_text.decode("utf-8", "replace")
    match = re.search(r"^#+ .*Refusal tokens\s*$(.*?)(?=^#+ )", text, re.M | re.S)
    require(match is not None, "the refusal token section is missing")
    return set(re.findall(r"`([a-z][a-z0-9_]+)`", match.group(1)))


def check_tokens(adapter_text, header_text, runbook_text, readme_text):
    reasons = reason_names(header_text)
    expected = adapter_tokens(adapter_text) | {"disc_" + reason for reason in reasons}
    documented = runbook_tokens(runbook_text)
    missing = sorted(expected - documented)
    extra = sorted(documented - expected)
    require(not missing and not extra,
            "token sets differ: missing " + ", ".join(missing) + "; extra " + ", ".join(extra))
    count = re.search(r"one of (\d+) stable reason names", readme_text.decode("utf-8", "replace"))
    require(count is not None, "the README reason count is missing")
    require(int(count.group(1)) == len(reasons),
            "the README reason count differs from the enum: %s != %d" % (count.group(1), len(reasons)))


def check_extension_contract(adapter_text, info_text, runbook_text, scene_text, disc_text):
    source = strip_c_comments(adapter_text.decode("utf-8", "replace"))
    match = re.search(r'valid_extensions = "([^"]+)"', source)
    require(match is not None, "the adapter extension string is missing")
    advertised = match.group(1)
    info = {}
    for line in info_text.decode("utf-8", "replace").splitlines():
        key, separator, value = line.partition("=")
        if separator:
            info[key.strip()] = value.strip().strip('"')
    require(info.get("supported_extensions") == advertised,
            "the .info extension string differs from the adapter")
    runbook = re.search(r"advertises the extensions `([^`]+)`",
                        runbook_text.decode("utf-8", "replace"))
    require(runbook is not None, "the runbook extension sentence is missing")
    require(runbook.group(1) == advertised,
            "the runbook extension string differs from the adapter")
    systems = set()
    for data in (scene_text, disc_text):
        systems |= {item.lower().lstrip(".") for item in system_fields(data)["extension"].split()}
    require(systems == {item.lower() for item in advertised.split("|")},
            "the ES-DE extension union differs from the adapter")


def tokens_group(adapter, header, runbook, readme, info, scene, disc):
    check_tokens(adapter, header, runbook, readme)
    check_extension_contract(adapter, info, runbook, scene, disc)
    refused("tokens-missing", lambda: check_tokens(
        adapter, header, replaced(runbook, b"- `disc_file_offset`\n", b""), readme))
    refused("tokens-extra", lambda: check_tokens(
        adapter, header,
        replaced(runbook, b"- `disc_gdi_unreadable`",
                 b"- `disc_gdi_unreadable`\n- `disc_extra`"), readme))
    refused("reason-count-stale", lambda: check_tokens(
        adapter, header, runbook,
        replaced(readme, b"one of 28 stable reason names",
                 b"one of 27 stable reason names")))
    refused("header-extra-enumerator", lambda: check_tokens(
        adapter,
        replaced(header, b"DBDISC_ARGUMENTS, DBDISC_BASE_LBA_MISSING",
                 b"DBDISC_ARGUMENTS, DBDISC_BASE_LBA_MISSING, DBDISC_EXTRA"),
        runbook, readme))
    refused("runbook-extension-drift", lambda: check_extension_contract(
        adapter, info,
        replaced(runbook, b"`bin|BIN|gdi|GDI`", b"`bin|BIN|gdi`"), scene, disc))
    refused("adapter-extension-drift", lambda: check_extension_contract(
        replaced(adapter, b'valid_extensions = "bin|BIN|gdi|GDI"',
                 b'valid_extensions = "bin|BIN|gdi"'), info, runbook, scene, disc))


def refused(name, check):
    """Run one planted control; count it when the check raises."""
    global controls
    try:
        check()
    except AssertionError:
        controls += 1
        print("CONTROL " + name + " refused")
    else:
        failures.append(name)


def replaced(data, old, new):
    require(old in data, "the mutation anchor is missing: " + old.decode("ascii", "replace"))
    return data.replace(old, new, 1)


def esde_group(scene, disc):
    check_scene_digest(scene)
    check_disc_system(disc)
    check_extensions(scene, disc)
    check_identity(scene, disc)

    flipped = bytearray(scene)
    flipped[scene.index(b"ES-DE")] ^= 0x01
    refused("scene-digest-mutation", lambda: check_scene_digest(bytes(flipped)))
    refused("disc-extension-bin", lambda: check_disc_system(
        replaced(disc, b"<extension>.gdi .GDI</extension>",
                 b"<extension>.gdi .GDI .bin</extension>")))
    refused("disc-second-system", lambda: check_disc_system(
        replaced(disc, b"</systemList>",
                 b"<system><name>second</name></system></systemList>")))
    refused("disc-scene-name", lambda: check_disc_system(
        replaced(disc, b"<name>dreamblast-disc-libretro</name>",
                 b"<name>dreamblast-libretro</name>")))
    refused("scene-gdi-extension", lambda: check_extensions(
        replaced(scene, b"<extension>.bin .BIN</extension>",
                 b"<extension>.bin .BIN .gdi</extension>"), disc))
    refused("identity-same-path", lambda: check_identity(
        scene, replaced(disc, b"%ROMPATH%/dreamblast-disc", b"%ROMPATH%/dreamblast")))


def main():
    scene = SCENE_XML.read_bytes()
    disc = DISC_XML.read_bytes()
    esde_group(scene, disc)
    adapter_group(ADAPTER.read_bytes(), ADAPTER_CMAKE.read_bytes())
    members_group(BUNDLE.read_bytes(), LANE.read_bytes(), PACKAGE.read_bytes())
    text_group({path: path.read_text(encoding="utf-8") for path in TEXT_DOCUMENTS})
    tokens_group(ADAPTER.read_bytes(), DISC_HEADER.read_bytes(), RUNBOOK.read_bytes(),
                 README.read_bytes(), INFO.read_bytes(), SCENE_XML.read_bytes(),
                 DISC_XML.read_bytes())
    require(not failures, "controls accepted: " + ", ".join(failures))
    require(controls > 0, "zero controls executed")
    require(controls == EXPECTED_CONTROLS,
            "ran %d controls, expected %d" % (controls, EXPECTED_CONTROLS))
    print("PASS: libretro_contract controls=%d/%d" % (controls, EXPECTED_CONTROLS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
