"""The binding renumbering of scripts/shader_wgsl.py, on hand-written modules: it needs no naga."""

import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))
import shader_wgsl as wgsl

TEXTURE_TYPE, STORAGE_IMAGE_TYPE, SAMPLER_TYPE, BUFFER_TYPE = 10, 11, 12, 13


def instruction(opcode, *operands):
    return [((len(operands) + 1) << 16) | opcode, *operands]


def module(*resources):
    """A module whose variables are (id, kind, set, binding), kind one of texture, storage-image, sampler, buffer."""
    words = [wgsl.SPIRV_MAGIC, 0x10000, 0, 100, 0]
    # OpTypeImage: result, sampled type, dim, depth, arrayed, ms, sampled (1 sampled, 2 storage), format.
    words += instruction(wgsl.OP_TYPE_IMAGE, TEXTURE_TYPE, 1, 1, 0, 0, 0, 1, 0)
    words += instruction(wgsl.OP_TYPE_IMAGE, STORAGE_IMAGE_TYPE, 1, 1, 0, 0, 0, 2, 0)
    words += instruction(wgsl.OP_TYPE_SAMPLER, SAMPLER_TYPE)
    types = {"texture": TEXTURE_TYPE, "storage-image": STORAGE_IMAGE_TYPE, "sampler": SAMPLER_TYPE, "buffer": BUFFER_TYPE}
    for variable, kind, descriptor_set, binding in resources:
        pointer = 50 + variable
        words += instruction(wgsl.OP_TYPE_POINTER, pointer, 0, types[kind])
        words += instruction(wgsl.OP_VARIABLE, pointer, variable, 0)
        words += instruction(wgsl.OP_DECORATE, variable, wgsl.DECORATION_DESCRIPTOR_SET, descriptor_set)
        words += instruction(wgsl.OP_DECORATE, variable, wgsl.DECORATION_BINDING, binding)
    return struct.pack(f"<{len(words)}I", *words)


def bindings(data):
    """Variable id -> binding."""
    words = struct.unpack(f"<{len(data) // 4}I", data)
    found, index = {}, wgsl.HEADER_WORDS
    while index < len(words):
        opcode, length = words[index] & 0xFFFF, words[index] >> 16
        if opcode == wgsl.OP_DECORATE and words[index + 2] == wgsl.DECORATION_BINDING:
            found[words[index + 1]] = words[index + 3]
        index += length
    return found


class RemapBindings(unittest.TestCase):
    def test_each_texture_and_its_sampler_get_two_bindings_in_a_row(self):
        shader = module((1, "texture", 2, 0), (2, "sampler", 2, 0), (3, "texture", 2, 1), (4, "sampler", 2, 1))
        self.assertEqual(bindings(wgsl.remap_bindings(shader)), {1: 0, 2: 1, 3: 2, 4: 3})

    def test_storage_resources_follow_the_pairs(self):
        shader = module((1, "texture", 0, 0), (2, "sampler", 0, 0), (3, "storage-image", 0, 1), (4, "buffer", 0, 2))
        self.assertEqual(bindings(wgsl.remap_bindings(shader)), {1: 0, 2: 1, 3: 2, 4: 3})

    def test_storage_alone_keeps_its_bindings(self):
        shader = module((1, "buffer", 0, 0), (2, "buffer", 0, 1))
        self.assertEqual(bindings(wgsl.remap_bindings(shader)), {1: 0, 2: 1})

    def test_uniform_sets_keep_their_bindings(self):
        shader = module((1, "buffer", 1, 0), (2, "buffer", 3, 2))
        self.assertEqual(wgsl.remap_bindings(shader), shader)

    def test_a_file_that_is_not_spirv_is_refused(self):
        with self.assertRaises(ValueError):
            wgsl.remap_bindings(bytes(20))


if __name__ == "__main__":
    unittest.main()
