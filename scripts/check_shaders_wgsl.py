#!/usr/bin/env python3
"""Checks that every compiled shader of the game still converts to WGSL, which the browser build needs.

    python3 scripts/check_shaders_wgsl.py [--naga <path>] [<folder of .spv files>]

The folder is src/shaders/compiled by default. Each SPIR-V file is converted with naga (cargo install naga-cli) the
way scripts/shader_wgsl.py converts the shipped .wgsl blobs, with the bindings XDL_wgpu expects; the check fails when
one does not convert, e.g. because it passes an array between shader stages. The files themselves are not changed.
With the default folder it also checks that the WGSL of RmlUi's backend shaders, which draw the interface, is current
(scripts/rmlui_shaders_wgsl.py).

naga does not run the uniformity analysis a browser runs, so a shader that passes here can still be rejected for
sampling in non-uniform control flow.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import rmlui_shaders_wgsl  # noqa: E402
import shader_wgsl  # noqa: E402


def main(arguments=None):
    arguments = list(sys.argv[1:] if arguments is None else arguments)
    result = shader_wgsl.main(["--check", *arguments])
    naga = []
    folders = []
    rest = iter(arguments)
    for argument in rest:
        if argument == "--naga":
            naga = ["--naga", next(rest, "naga")]
        elif not argument.startswith("-"):
            folders.append(argument)
    if folders:
        return result
    return rmlui_shaders_wgsl.main(["--check", *naga]) or result


if __name__ == "__main__":
    sys.exit(main())
