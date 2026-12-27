"""Reference networks and outputs for DenseNetwork, computed with NumPy in double precision.

    python dense_reference.py > DenseReference.inc

pack() writes the format that DenseNetwork::load() reads: use it to export trained layers.
"""
import struct
import sys
import zlib

import numpy as np

ACTIVATIONS = {
    "linear": (0, lambda x: x),
    "relu": (1, lambda x: np.maximum(0, x)),
    "leakyRelu": (2, lambda x: np.where(x > 0, x, 0.01 * x)),
    "tanh": (3, np.tanh),
    "sigmoid": (4, lambda x: 1 / (1 + np.exp(-x))),
    "softsign": (5, lambda x: x / (1 + np.abs(x))),
    "silu": (6, lambda x: x / (1 + np.exp(-x))),
}


def pack(layers):
    """layers: (weights [outputs, inputs], biases [outputs], activation name) in order."""
    body = struct.pack("<II", layers[0][0].shape[1], len(layers))
    for weights, _, activation in layers:
        body += struct.pack("<II", weights.shape[0], ACTIVATIONS[activation][0])
    for weights, biases, _ in layers:
        body += np.asarray(weights, "<f4").tobytes() + np.asarray(biases, "<f4").tobytes()
    return b"CYDN" + struct.pack("<III", 1, 16 + len(body), zlib.crc32(body)) + body


def evaluate(layers, frames):
    values = frames.astype(np.float64)
    for weights, biases, activation in layers:
        values = ACTIVATIONS[activation][1](values @ weights.astype(np.float64).T + biases)
    return values


def network(random, inputs, shape):
    layers = []
    for outputs, activation in shape:
        scale = 1.6 / np.sqrt(inputs)
        layers.append((random.normal(0, scale, (outputs, inputs)).astype(np.float32),
                       random.normal(0, 0.3, outputs).astype(np.float32), activation))
        inputs = outputs
    return layers


def emit(name, values, form, per_line):
    print(f"inline constexpr std::array {name}{{")
    for at in range(0, len(values), per_line):
        print("    " + ", ".join(form(v) for v in values[at:at + per_line]) + ",")
    print("};")


def main():
    random = np.random.default_rng(20261227)
    print("// Written by dense_reference.py. Do not edit.")
    print("#include <array>")
    shapes = {
        "every": (4, [(9, "linear"), (8, "relu"), (7, "leakyRelu"), (10, "tanh"), (8, "sigmoid"),
                      (9, "softsign"), (8, "silu"), (3, "linear")]),
        "shaper": (2, [(16, "tanh"), (16, "tanh"), (1, "linear")]),
    }
    for name, (inputs, shape) in shapes.items():
        layers = network(random, inputs, shape)
        frames = random.normal(0, 1, (12, inputs)).astype(np.float32)
        frames[-1] *= 40  # Far into the saturations.
        packed = pack(layers)
        emit(name + "Network", np.frombuffer(packed, "<u4"), lambda v: f"0x{v:08x}u", 8)
        emit(name + "Inputs", frames.ravel(), lambda v: f"{float(v)!r}", 4)
        emit(name + "Outputs", evaluate(layers, frames).ravel(), lambda v: f"{float(v)!r}", 4)


if __name__ == "__main__":
    sys.stdout.reconfigure(newline="\n")
    main()
