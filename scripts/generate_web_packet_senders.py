#!/usr/bin/env python3
"""Generates the web target's packet senders from OpenMU's packet definitions.

On desktop the packet senders are the network library's exports (ClientLibrary, generated with
GenerateExtensionsDotNet.xslt from the same XML). A browser can load no such library, so the web target builds the
packets itself: this script writes one C++ function per sender, with the C signature of its binding typedef
(src/source/Dotnet/PacketBindings_*.h) and the packet layout of its definition, plus the table the web symbol source
finds them in.

    python scripts/generate_web_packet_senders.py            # writes the senders
    python scripts/generate_web_packet_senders.py --check    # fails when the written file is stale
    python scripts/generate_web_packet_senders.py --cases DIR
        # writes the conformance test: cases.json, a C# harness that builds every case with OpenMU's packet library
        # and a C++ one that builds it with the generated senders; their outputs must be the same

Packets with a Structure[] field have no sender, as in the desktop library.
"""

from __future__ import annotations

import argparse
import json
import random
import re
import sys
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
PACKAGE = REPO / ".nuget" / "munique.openmu.network.packets" / "0.11.0" / "content"
BINDINGS = REPO / "src" / "source" / "Dotnet"
OUTPUT = REPO / "src" / "source" / "Network" / "Web" / "Adapters" / "WebPacketSenders.generated.cpp"
NS = "{http://www.munique.net/OpenMU/PacketDefinitions}"

# (XML file, binding header, C# namespace)
GROUPS = [
    ("ConnectServer/ConnectServerPackets.xml", "PacketBindings_ConnectServer.h", "ConnectServer"),
    ("ChatServer/ChatServerPackets.xml", "PacketBindings_ChatServer.h", "ChatServer"),
    ("ClientToServer/ClientToServerPackets.xml", "PacketBindings_ClientToServer.h", "ClientToServer"),
]

HEADER_TYPES = {
    "C1Header": (0xC1, False),
    "C1HeaderWithSubCode": (0xC1, True),
    "C2Header": (0xC2, False),
    "C2HeaderWithSubCode": (0xC2, True),
    "C3Header": (0xC3, False),
    "C3HeaderWithSubCode": (0xC3, True),
    "C4Header": (0xC4, False),
    "C4HeaderWithSubCode": (0xC4, True),
}

# The C parameter type of each field type (Common.xslt's nativetype); enums are handled apart.
NATIVE_TYPES = {
    "Boolean": "BYTE",
    "Byte": "BYTE",
    "ShortLittleEndian": "uint16_t",
    "ShortBigEndian": "uint16_t",
    "IntegerLittleEndian": "uint32_t",
    "IntegerBigEndian": "uint32_t",
    "LongLittleEndian": "uint64_t",
    "LongBigEndian": "uint64_t",
    "String": "const char16_t*",
    "Binary": "const BYTE*",
}


# Parameter names the field names could give that C++ reserves.
CPP_KEYWORDS = {"class", "default", "delete", "new", "operator", "private", "public", "register", "switch", "template",
                "this", "throw", "union", "auto", "char", "int", "long", "short", "signed", "unsigned", "void",
                "bool", "true", "false", "do", "for", "if", "else", "while", "return", "case", "break", "continue",
                "goto", "static", "struct", "enum", "const", "volatile", "inline", "friend", "virtual", "explicit",
                "export", "namespace", "using", "typename", "typedef", "mutable", "catch", "try", "sizeof",
                "float", "double", "extern", "and", "or", "not", "xor", "concept", "requires", "module", "import"}


@dataclass
class Field:
    name: str
    type: str
    index: int
    length: int | None
    left_shifted: int | None
    type_name: str | None
    default: str | None

    @property
    def param(self) -> str:
        name = self.name[0].lower() + self.name[1:]
        return name + "Value" if name in CPP_KEYWORDS else name

    @property
    def variable(self) -> bool:
        return self.type in ("String", "Binary") and self.length is None


@dataclass
class Packet:
    name: str
    header: str
    code: int
    sub_code: int | None
    length: int | None
    fields: list[Field] = field(default_factory=list)
    group: str = ""
    # The enums the packet declares, nested in its C# type.
    enums: set[str] = field(default_factory=set)

    @property
    def sender(self) -> str:
        return "Send" + self.name

    def parameter_fields(self) -> list[Field]:
        # xsl:sort select="pd:DefaultValue": a stable text sort, fields without one (empty) first.
        return sorted(self.fields, key=lambda f: f.default or "")


def text(element: ET.Element, tag: str) -> str | None:
    child = element.find(NS + tag)
    return child.text.strip() if child is not None and child.text else None


def load_packets(xml: Path, group: str) -> list[Packet]:
    root = ET.parse(xml).getroot()
    packets = []
    for element in root.iter(NS + "Packet"):
        fields = []
        has_structures = False
        for f in element.iter(NS + "Field"):
            kind = text(f, "Type")
            if kind == "Structure[]":
                has_structures = True
                continue
            length = text(f, "Length")
            shifted = text(f, "LeftShifted")
            fields.append(Field(
                name=text(f, "Name"), type=kind, index=int(text(f, "Index")),
                length=int(length) if length else None, left_shifted=int(shifted) if shifted else None,
                type_name=text(f, "TypeName"), default=text(f, "DefaultValue")))
        if has_structures:
            continue
        sub_code = text(element, "SubCode")
        length = text(element, "Length")
        packets.append(Packet(
            name=text(element, "Name"), header=text(element, "HeaderType"), code=int(text(element, "Code"), 16),
            sub_code=int(sub_code, 16) if sub_code else None, length=int(length) if length else None,
            fields=fields, group=group,
            enums={text(e, "Name") for e in element.iter(NS + "Enum")}))
    return packets


TYPEDEF = re.compile(r"typedef void\(CORECLR_DELEGATE_CALLTYPE\* (\w+)\)\((.*)\);")


def load_signatures(header: Path) -> dict[str, list[str]]:
    signatures = {}
    for line in header.read_text(encoding="utf-8-sig").splitlines():
        match = TYPEDEF.match(line.strip())
        if match:
            signatures[match.group(1)] = [p.strip() for p in match.group(2).split(",")]
    return signatures


def native_type(f: Field) -> str:
    if f.type == "Enum":
        return "uint32_t" if "." in f.type_name else f.type_name
    return NATIVE_TYPES[f.type]


def parameters(packet: Packet) -> list[tuple[str, str]]:
    """The sender's (type, name) parameters after the handle, in the binding's order."""
    result = []
    for f in packet.parameter_fields():
        result.append((native_type(f), f.param))
        if f.type == "Binary":
            result.append(("uint32_t", f.param + "ByteLength"))
    return result


def check_signature(packet: Packet, signature: list[str]) -> None:
    expected = ["int32_t"] + [t for t, _ in parameters(packet)]
    if signature != expected:
        raise SystemExit(f"{packet.sender}: the binding is ({', '.join(signature)}), the definition gives "
                         f"({', '.join(expected)})")


def size_expression(packet: Packet) -> str:
    if packet.length is not None:
        return str(packet.length)
    variable = [f for f in packet.fields if f.variable]
    if len(variable) != 1:
        raise SystemExit(f"{packet.sender}: {len(variable)} fields of variable length")
    f = variable[0]
    if f.type == "Binary":
        return f"{f.index} + static_cast<std::size_t>({f.param}ByteLength)"
    # OpenMU leaves room for a terminating zero after a string that runs to the packet's end.
    return f"{f.index} + Utf8Length({f.param}) + 1"


def write_statement(f: Field) -> str:
    p = f.param
    if f.type in ("Byte", "Enum"):
        value = f"static_cast<uint8_t>({p})"
        if f.length is not None and f.length < 8:
            return f"packet.Bits({f.index}, {value}, {f.length}, {f.left_shifted or 0});"
        return f"packet.Byte({f.index}, {value});"
    if f.type == "Boolean":
        return f"packet.Boolean({f.index}, {p} == 1, {f.left_shifted or 0});"
    if f.type in ("ShortLittleEndian", "IntegerLittleEndian", "LongLittleEndian"):
        return f"packet.LittleEndian({f.index}, {p});"
    if f.type in ("ShortBigEndian", "IntegerBigEndian", "LongBigEndian"):
        return f"packet.BigEndian({f.index}, {p});"
    extent = "packet.Rest(" + str(f.index) + ")" if f.length is None else str(f.length)
    if f.type == "String":
        return f"packet.String({f.index}, {extent}, {p});"
    if f.type == "Binary":
        return f"packet.Binary({f.index}, {extent}, {p}, {p}ByteLength);"
    raise SystemExit(f"field {f.name}: type {f.type} has no writer")


def render_sender(packet: Packet) -> str:
    params = "".join(f", {t} {n}" for t, n in parameters(packet))
    packet_type, with_sub_code = HEADER_TYPES[packet.header]
    # A sub-code header without a sub-code (the chat server's Authenticate) keeps it zero.
    sub_code = f", 0x{packet.sub_code or 0:02X}" if with_sub_code else ""
    lines = [
        f"void {packet.sender}(int32_t handle{params})",
        "{",
        f"    PacketBuilder packet(0x{packet_type:02X}, {size_expression(packet)}, 0x{packet.code:02X}{sub_code});",
    ]
    lines += ["    " + write_statement(f) for f in packet.fields]
    lines += ["    packet.SendTo(handle);", "}"]
    return "\n".join(lines)


def collect() -> list[Packet]:
    packets = []
    for xml, header, group in GROUPS:
        signatures = load_signatures(BINDINGS / header)
        group_packets = load_packets(PACKAGE / xml, group)
        names = {p.sender for p in group_packets}
        if names != set(signatures):
            raise SystemExit(f"{header}: senders {sorted(set(signatures) ^ names)} differ from {xml}")
        for packet in group_packets:
            check_signature(packet, signatures[packet.sender])
        packets += group_packets
    return packets


def render(packets: list[Packet]) -> str:
    out = [
        "// Generated by scripts/generate_web_packet_senders.py from OpenMU's packet definitions",
        "// (MUnique.OpenMU.Network.Packets 0.11.0). Do not edit; run the script again.",
        "//",
        "// The web target's packet senders: the exports the desktop network library has (ClientLibrary), built here",
        "// because a browser can load no such library. Each has its binding's signature (Dotnet/PacketBindings_*.h).",
        "#include \"Network/Web/WebPacketBuilder.h\"",
        "#include \"Network/Web/WebPacketSenders.h\"",
        "",
        "#include \"Dotnet/PacketFunctions_CommonEnums.h\"",
        "#include \"Dotnet/PacketFunctions_ClientToServer_Enums.h\"",
        "#include \"Dotnet/PacketFunctions_ConnectServer_Enums.h\"",
        "",
        "namespace Network::Web",
        "{",
        "namespace",
        "{",
        "using BYTE = std::uint8_t;",
        "",
    ]
    for packet in packets:
        out += [render_sender(packet), ""]
    out += ["} // namespace", "", "const std::vector<NamedSender>& GeneratedPacketSenders()", "{",
            "    static const std::vector<NamedSender> senders{"]
    out += [f"        {{\"{p.sender}\", reinterpret_cast<void*>(&{p.sender})}}," for p in packets]
    out += ["    };", "    return senders;", "}", "} // namespace Network::Web", ""]
    return "\n".join(out)


# --- Conformance cases -------------------------------------------------------------------------------------------


def case_values(packet: Packet, rng: random.Random, long_strings: bool) -> list:
    values = []
    for f in packet.parameter_fields():
        if f.type == "Boolean":
            values.append(rng.randint(0, 1))
        elif f.type in ("Byte", "Enum"):
            bits = f.length if f.length is not None and f.length < 8 else 8
            values.append(rng.randrange(1 << bits))
        elif f.type.startswith("Short"):
            values.append(rng.randrange(1 << 16))
        elif f.type.startswith("Integer"):
            values.append(rng.randrange(1 << 32))
        elif f.type.startswith("Long"):
            values.append(rng.randrange(1 << 64))
        elif f.type == "String":
            room = f.length if f.length is not None else 12
            base = "Kapi ñ€" if not long_strings else "Kapi ñ€ " * 8
            values.append(base[: room - 1] if not long_strings else base)
        elif f.type == "Binary":
            count = f.length if f.length is not None else 5
            values.append([rng.randrange(256) for _ in range(count)])
    return values


def cases(packets: list[Packet]) -> list[dict]:
    result = []
    for packet in packets:
        rng = random.Random(packet.sender)
        result.append({"sender": packet.sender, "values": case_values(packet, rng, False)})
        if any(f.type == "String" for f in packet.fields):
            result.append({"sender": packet.sender, "values": case_values(packet, rng, True)})
    return result


def cs_literal(f: Field, value, packet: Packet | None) -> str:
    if f.type == "String":
        return json.dumps(value, ensure_ascii=True).replace("\\u", "\\u")
    if f.type == "Binary":
        return "new byte[] {" + ", ".join(str(v) for v in value) + "}"
    if f.type == "Enum":
        if "." in f.type_name:
            return f"(MUnique.OpenMU.Network.Packets.{f.type_name}){value}"
        if packet is not None and f.type_name in packet.enums:
            return f"({packet.name}.{f.type_name}){value}"
        return f"({f.type_name}){value}"
    if f.type.startswith("Long"):
        return f"{value}UL"
    if f.type.startswith("Integer"):
        return f"{value}U"
    if f.type.startswith("Short"):
        return f"(ushort){value}"
    if f.type == "Boolean":
        return "true" if value == 1 else "false"
    return f"(byte){value}"


def render_cs(packets: dict[str, Packet], all_cases: list[dict]) -> str:
    out = [
        "// Generated by scripts/generate_web_packet_senders.py --cases. Builds every case with OpenMU's packets.",
        "using System;", "using System.Text;", "using MUnique.OpenMU.Network.Packets;",
        "using MUnique.OpenMU.Network.Packets.ClientToServer;", "using MUnique.OpenMU.Network.Packets.ConnectServer;",
        "using MUnique.OpenMU.Network.Packets.ChatServer;", "", "static class Cases", "{",
        "    static string Hex(byte[] b) => Convert.ToHexString(b);", "",
        "    public static void Run()", "    {",
    ]
    for number, case in enumerate(all_cases):
        packet = packets[case["sender"]]
        ordered = packet.parameter_fields()
        by_field = dict(zip((f.name for f in ordered), case["values"]))
        if packet.length is not None:
            size = f"{packet.name}Ref.Length"
        else:
            f = next(f for f in packet.fields if f.variable)
            v = by_field[f.name]
            count = len(v) if f.type == "Binary" else f"Encoding.UTF8.GetByteCount({cs_literal(f, v, None)})"
            size = f"{packet.name}Ref.GetRequiredSize({count})"
        out.append("        try")
        out.append("        {")
        out.append(f"            var data = new byte[{size}];")
        out.append(f"            var packet = new {packet.name}Ref(data);")
        for f in packet.fields:
            v = by_field[f.name]
            literal = cs_literal(f, v, packet)
            if f.type == "Binary":
                out.append(f"            new Span<byte>({literal}).CopyTo(packet.{f.name});")
            else:
                out.append(f"            packet.{f.name} = {literal};")
        out.append(f"            Console.WriteLine(\"{number} \" + Hex(data));")
        out.append("        }")
        out.append(f"        catch (Exception) {{ Console.WriteLine(\"{number} -\"); }}")
    out += ["    }", "}", ""]
    return "\n".join(out)


def cpp_literal(f: Field, value, number: int, slot: int) -> tuple[str, list[str]]:
    if f.type == "String":
        escaped = "".join(c if 32 <= ord(c) < 127 and c not in "\\\"" else f"\\u{ord(c):04x}" for c in value)
        return f"u\"{escaped}\"", []
    if f.type == "Binary":
        name = f"binary{number}_{slot}"
        return name, [f"    static const BYTE {name}[] = {{{', '.join(str(v) for v in value)}}};"]
    if f.type == "Enum":
        return f"static_cast<{native_type(f)}>({value})", []
    if f.type.startswith("Long"):
        return f"{value}ULL", []
    return f"{value}U", []


def render_cpp(packets: dict[str, Packet], all_cases: list[dict]) -> str:
    out = [
        "// Generated by scripts/generate_web_packet_senders.py --cases. Builds every case with the web senders.",
        "#include \"Network/Web/WebPacketSenders.h\"", "#include \"Dotnet/PacketFunctions_CommonEnums.h\"",
        "#include \"Dotnet/PacketFunctions_ClientToServer_Enums.h\"",
        "#include \"Dotnet/PacketFunctions_ConnectServer_Enums.h\"",
        "#include <cstdio>", "#include <cstring>", "#include <string>",
        "", "using BYTE = uint8_t;", "void Run(void (*print)(int number))", "{",
        "    const auto find = [](const char* name) -> void* {",
        "        for (const auto& sender : Network::Web::GeneratedPacketSenders())",
        "            if (std::strcmp(sender.name, name) == 0) return sender.address;",
        "        return nullptr;", "    };",
    ]
    for number, case in enumerate(all_cases):
        packet = packets[case["sender"]]
        ordered = packet.parameter_fields()
        arguments, setup = [], []
        for slot, (f, v) in enumerate(zip(ordered, case["values"])):
            literal, lines = cpp_literal(f, v, number, slot)
            setup += lines
            arguments.append(literal)
            if f.type == "Binary":
                arguments.append(f"{len(v)}U")
        types = ", ".join(["int32_t"] + [t for t, _ in parameters(packet)])
        out.append("    {")
        out += setup
        out.append(f"        using Function = void (*)({types});")
        out.append(f"        reinterpret_cast<Function>(find(\"{packet.sender}\"))({', '.join(['1'] + arguments)});")
        out.append(f"        print({number});")
        out.append("    }")
    out += ["}", ""]
    return "\n".join(out)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--cases", type=Path)
    args = parser.parse_args(argv)

    packets = collect()
    if args.cases:
        args.cases.mkdir(parents=True, exist_ok=True)
        all_cases = cases(packets)
        by_name = {p.sender: p for p in packets}
        (args.cases / "cases.json").write_text(json.dumps(all_cases, indent=1), encoding="utf-8")
        (args.cases / "Cases.cs").write_text(render_cs(by_name, all_cases), encoding="utf-8")
        (args.cases / "cases.cpp").write_text(render_cpp(by_name, all_cases), encoding="utf-8")
        print(f"{len(all_cases)} cases for {len(packets)} senders written to {args.cases}")
        return 0

    content = render(packets)
    if args.check:
        current = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if current != content:
            print(f"{OUTPUT.relative_to(REPO)} is stale: run scripts/generate_web_packet_senders.py", file=sys.stderr)
            return 1
        return 0
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(content, encoding="utf-8", newline="\n")
    print(f"{len(packets)} senders written to {OUTPUT.relative_to(REPO)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
