#include <cydsp/CyDSP.h>
#include <array>

int main() {
    cydsp::Gain<float> gain;
    cydsp::TimeStretch<float> stretch;
    const cydsp::ProcessSpec spec{48000, 64, 1};
    if (gain.prepare(spec) != cydsp::Status::ok ||
        stretch.prepare(spec, 64, true) != cydsp::Status::ok)
        return 1;
    std::array<float, 64> input{}, output{};
    float* source = input.data();
    float* destination = output.data();
    const cydsp::AudioBlock<float> in{&source, 1, input.size()};
    const cydsp::AudioBlock<float> out{&destination, 1, output.size()};
    if (gain.process(in, in) != cydsp::Status::ok ||
        stretch.process(in, out) != cydsp::Status::ok)
        return 2;
    gain.reset();
    stretch.reset();
    return 0;
}
