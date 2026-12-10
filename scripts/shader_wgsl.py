#!/usr/bin/env python3
"""Converts the game's compiled SPIR-V shaders to the WGSL the browser build's WebGPU device (XDL_wgpu) takes.

    python3 scripts/shader_wgsl.py [--naga <path>] [--check] [<.spv file or folder> ...]

Each .spv becomes a .wgsl beside it (src/shaders/compiled by default); --check converts into a temporary folder and
only reports, as Quality Gates does (scripts/check_shaders_wgsl.py).

SDL GPU numbers a stage's resources in SPIR-V as: set 0 (vertex) or 2 (fragment) holds the sampled textures and their
samplers, each pair on one binding 0..n-1, then the storage textures and storage buffers from binding n; set 1 or 3
holds the uniform buffers. WGSL forbids two resources on one binding, and XDL_wgpu lays the group out as texture N at
binding 2N, its sampler at 2N+1, then the storage resources in order. So a sampled texture at binding b moves to 2b,
its sampler to 2b+1, and a storage resource at binding b (b >= n) to b + n. Uniform sets keep their bindings.

naga does not run the uniformity analysis a browser runs, so a shader that converts here can still be rejected for
sampling in non-uniform control flow.
"""
import argparse
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

DEFAULT_FOLDER = Path(__file__).resolve().parent.parent / "src" / "shaders" / "compiled"
NAGA_VERSION = "30.0.2"

SPIRV_MAGIC = 0x07230203
HEADER_WORDS = 5
OP_TYPE_IMAGE = 25
OP_TYPE_SAMPLER = 26
OP_TYPE_SAMPLED_IMAGE = 27
OP_TYPE_ARRAY = 28
OP_TYPE_RUNTIME_ARRAY = 29
OP_TYPE_POINTER = 32
OP_VARIABLE = 59
OP_DECORATE = 71
DECORATION_BINDING = 33
DECORATION_DESCRIPTOR_SET = 34
# The sets that hold a stage's textures, samplers and storage resources (vertex, fragment).
SAMPLER_STORAGE_SETS = (0, 2)


def _resource_kind(type_id, opcodes):
    """'texture', 'sampler', 'combined' or 'storage' for the type a resource variable points to."""
    instruction = opcodes.get(type_id)
    while instruction and instruction[0] in (OP_TYPE_ARRAY, OP_TYPE_RUNTIME_ARRAY):
        instruction = opcodes.get(instruction[2])
    if instruction is None:
        return "storage"
    opcode = instruction[0]
    if opcode == OP_TYPE_SAMPLER:
        return "sampler"
    if opcode == OP_TYPE_SAMPLED_IMAGE:
        return "combined"
    if opcode == OP_TYPE_IMAGE:
        # Operand "Sampled": 1 is a sampled image, 2 a storage image.
        return "texture" if instruction[7] == 1 else "storage"
    return "storage"


def remap_bindings(data):
    """The SPIR-V module with its sampler/storage bindings renumbered for XDL_wgpu (see the module docstring)."""
    words = list(struct.unpack(f"<{len(data) // 4}I", data))
    if len(words) < HEADER_WORDS or words[0] != SPIRV_MAGIC:
        raise ValueError("not a little-endian SPIR-V module")

    # Result id -> (opcode, operands...) for the types, pointer id -> pointee, variable id -> pointer type.
    opcodes, pointers, variables = {}, {}, {}
    sets, binding_words = {}, {}
    index = HEADER_WORDS
    while index < len(words):
        opcode, length = words[index] & 0xFFFF, words[index] >> 16
        if length == 0:
            raise ValueError("an instruction of length 0")
        operands = words[index + 1:index + length]
        if opcode in (OP_TYPE_IMAGE, OP_TYPE_SAMPLER, OP_TYPE_SAMPLED_IMAGE, OP_TYPE_ARRAY, OP_TYPE_RUNTIME_ARRAY):
            opcodes[operands[0]] = (opcode, *operands)
        elif opcode == OP_TYPE_POINTER:
            pointers[operands[0]] = operands[2]
        elif opcode == OP_VARIABLE:
            variables[operands[1]] = operands[0]
        elif opcode == OP_DECORATE and operands[1] == DECORATION_DESCRIPTOR_SET:
            sets[operands[0]] = operands[2]
        elif opcode == OP_DECORATE and operands[1] == DECORATION_BINDING:
            binding_words[operands[0]] = index + 3
        index += length

    resources = []
    for variable, position in binding_words.items():
        descriptor_set = sets.get(variable)
        if descriptor_set not in SAMPLER_STORAGE_SETS:
            continue
        kind = _resource_kind(pointers.get(variables.get(variable)), opcodes)
        if kind == "combined":
            raise ValueError(f"set {descriptor_set}: combined image samplers are not supported, use a texture and a sampler")
        resources.append((descriptor_set, kind, position))

    for descriptor_set in SAMPLER_STORAGE_SETS:
        in_set = [(kind, position) for (s, kind, position) in resources if s == descriptor_set]
        sampled = {words[position] for kind, position in in_set if kind in ("texture", "sampler")}
        pair_count = max(sampled) + 1 if sampled else 0
        for kind, position in in_set:
            binding = words[position]
            if kind == "texture":
                words[position] = 2 * binding
            elif kind == "sampler":
                words[position] = 2 * binding + 1
            else:
                if binding < pair_count:
                    raise ValueError(f"set {descriptor_set}: storage resource at binding {binding} among the samplers")
                words[position] = binding + pair_count
    return struct.pack(f"<{len(words)}I", *words)


def find_naga(requested):
    """The naga executable, also from ~/.cargo/bin where cargo install puts it."""
    found = shutil.which(requested)
    if found is None and requested == "naga":
        found = shutil.which("naga", path=str(Path.home() / ".cargo" / "bin"))
    return found


def convert(naga, shader, target, work):
    """naga's error for a shader that does not convert, else None; writes the WGSL to target."""
    try:
        remapped = remap_bindings(shader.read_bytes())
    except ValueError as error:
        return str(error)
    source = work / shader.name
    source.write_bytes(remapped)
    # The SPIR-V already has SDL GPU's clip space (y up, as D3D and WebGPU), which SDL's Vulkan backend flips with its
    # viewport; naga's own flip for Vulkan SPIR-V would turn the picture upside down.
    result = subprocess.run([naga, "--keep-coordinate-space", str(source), str(target)], capture_output=True,
                            text=True)
    if result.returncode == 0:
        return None
    return (result.stderr or result.stdout).strip() or f"naga exited with {result.returncode}"


def collect(paths):
    shaders = []
    for path in paths:
        shaders.extend(sorted(path.glob("*.spv")) if path.is_dir() else [path])
    return shaders


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("paths", nargs="*", type=Path, default=[DEFAULT_FOLDER])
    parser.add_argument("--naga", default="naga")
    parser.add_argument("--check", action="store_true", help="convert into a temporary folder and only report")
    parser.add_argument("--output", type=Path, help="the .wgsl to write, for a single .spv")
    options = parser.parse_args(arguments)

    naga = find_naga(options.naga)
    if naga is None:
        print(f"naga not found ({options.naga}): cargo install naga-cli --version {NAGA_VERSION} --locked", file=sys.stderr)
        return 1
    shaders = collect(options.paths)
    if not shaders:
        print(f"No .spv files in {', '.join(map(str, options.paths))}", file=sys.stderr)
        return 1
    if options.output and len(shaders) != 1:
        print("--output takes a single .spv", file=sys.stderr)
        return 1

    failed = 0
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        for shader in shaders:
            if options.check:
                target = work / (shader.stem + ".wgsl")
            else:
                target = options.output or shader.with_suffix(".wgsl")
            error = convert(naga, shader, target, work)
            if error:
                failed += 1
                print(f"FAIL {shader.name}\n{error}")
            elif not options.check:
                # naga writes the platform's line endings; the blobs are LF like the rest of the tree.
                target.write_bytes(target.read_bytes().replace(b"\r\n", b"\n"))
    verb = "convert" if options.check else "converted"
    print(f"{len(shaders) - failed} of {len(shaders)} shaders {verb} to WGSL.")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
