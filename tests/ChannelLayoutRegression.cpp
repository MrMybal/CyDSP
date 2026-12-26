#include <array>
#include <cmath>
#include <cydsp/CyDSP.h>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>
namespace {
using namespace cydsp;
void require(bool value, const std::string& what) {
    if (!value)
        throw std::runtime_error("channel layouts: " + what);
}
// The gains of CyDAW's channelConversion, read from that program: from mono to 7.1 in the order
// of namedLayouts, each to the same eight. One group per output, one character per input:
// . is 0, 1 is 1, h is 1/2, r is 1/sqrt(2), q is 1/(2 sqrt(2)).
constexpr std::array<const char*, 64> reference{
    "1",
    "1 1",
    "1 1 .",
    "1 1 . .",
    "1 1 . . .",
    "1 1 . . . .",
    "1 1 . . . . .",
    "1 1 . . . . . .",
    "hh",
    "1. .1",
    "1. .1 ..",
    "1. .1 .. ..",
    "1. .1 .. .. ..",
    "1. .1 .. .. .. ..",
    "1. .1 .. .. .. .. ..",
    "1. .1 .. .. .. .. .. ..",
    "hhr",
    "1.r .1r",
    "1.. .1. ..1",
    "1.r .1r ... ...",
    "1.. .1. ..1 ... ...",
    "1.. .1. ..1 ... ... ...",
    "1.. .1. ..1 ... ... ... ...",
    "1.. .1. ..1 ... ... ... ... ...",
    "hhqq",
    "1.r. .1.r",
    "1.r. .1.r ....",
    "1... .1.. ..1. ...1",
    "1... .1.. .... ..1. ...1",
    "1... .1.. .... .... ..1. ...1",
    "1... .1.. .... .... .... ..1. ...1",
    "1... .1.. .... .... .... .... ..1. ...1",
    "hhrqq",
    "1.rr. .1r.r",
    "1..r. .1..r ..1..",
    "1.r.. .1r.. ...1. ....1",
    "1.... .1... ..1.. ...1. ....1",
    "1.... .1... ..1.. ..... ...1. ....1",
    "1.... .1... ..1.. ..... ..... ...1. ....1",
    "1.... .1... ..1.. ..... ..... ..... ...1. ....1",
    "hhr.qq",
    "1.r.r. .1r..r",
    "1...r. .1...r ..1...",
    "1.r... .1r... ....1. .....1",
    "1..... .1.... ..1... ....1. .....1",
    "1..... .1.... ..1... ...1.. ....1. .....1",
    "1..... .1.... ..1... ...... ...... ....1. .....1",
    "1..... .1.... ..1... ...1.. ...... ...... ....1. .....1",
    "hhrqqqq",
    "1.rr.r. .1r.r.r",
    "1..r.r. .1..r.r ..1....",
    "1.r.... .1r.... ...1.1. ....1.1",
    "1...... .1..... ..1.... ...1.1. ....1.1",
    "1...... .1..... ..1.... ....... ...1.1. ....1.1",
    "1...... .1..... ..1.... ...1... ....1.. .....1. ......1",
    "1...... .1..... ..1.... ....... ...1... ....1.. .....1. ......1",
    "hhr.qqqq",
    "1.r.r.r. .1r..r.r",
    "1...r.r. .1...r.r ..1.....",
    "1.r..... .1r..... ....1.1. .....1.1",
    "1....... .1...... ..1..... ....1.1. .....1.1",
    "1....... .1...... ..1..... ...1.... ....1.1. .....1.1",
    "1....... .1...... ..1..... ....1... .....1.. ......1. .......1",
    "1....... .1...... ..1..... ...1.... ....1... .....1.. ......1. .......1"};
double gainOf(char symbol) {
    switch (symbol) {
    case '1':
        return 1;
    case 'h':
        return 0.5;
    case 'r':
        return std::numbers::sqrt2 / 2;
    case 'q':
        return std::numbers::sqrt2 / 4;
    default:
        return 0;
    }
}
void names() {
    constexpr std::array<const char*, 8> expected{"mono", "stereo", "lcr", "quad",
                                                  "5.0",  "5.1",    "7.0", "7.1"};
    constexpr std::array<const char*, 8> speakers{"M",
                                                  "L R",
                                                  "L R C",
                                                  "L R Ls Rs",
                                                  "L R C Ls Rs",
                                                  "L R C LFE Ls Rs",
                                                  "L R C Lb Rb Ls Rs",
                                                  "L R C LFE Lb Rb Ls Rs"};
    const auto named = namedLayouts();
    require(named.size() == 8, "eight names");
    for (std::size_t i = 0; i < 8; ++i) {
        std::string order;
        for (const auto speaker : named[i].speakers)
            order += (order.empty() ? "" : " ") + std::string(speakerName(speaker));
        require(named[i].name == expected[i] && order == speakers[i] &&
                    findLayout(expected[i]) == &named[i],
                expected[i]);
    }
    require(!findLayout("5.1.4") && !findLayout("") && speakerName(Speaker{99}).empty(),
            "unknown names");
}
void conversions() {
    const auto named = namedLayouts();
    for (std::size_t f = 0; f < 8; ++f)
        for (std::size_t t = 0; t < 8; ++t) {
            const auto &from = named[f], &to = named[t];
            const std::string pair = std::string(from.name) + " to " + std::string(to.name);
            std::vector<double> matrix(from.channels() * to.channels(), 9);
            require(layoutMatrix(from, to, matrix) == Status::ok, pair);
            const std::string text = reference[f * 8 + t];
            require(text.size() == to.channels() * (from.channels() + 1) - 1, pair + " size");
            for (std::size_t out = 0; out < to.channels(); ++out)
                for (std::size_t in = 0; in < from.channels(); ++in)
                    require(std::abs(matrix[out * from.channels() + in] -
                                     gainOf(text[out * (from.channels() + 1) + in])) < 1e-15,
                            pair + " gain");
            ChannelMatrix<float> mixer;
            require(mixer.prepare({48000, 32, from.channels()}, to.channels(), matrix) ==
                            Status::ok &&
                        mixer.setMatrix(matrix, 16) == Status::ok,
                    pair + " in ChannelMatrix");
        }
}
// A voice in the centre of a 5.1 programme, on a stereo output.
void centreIsHeard() {
    std::array<double, 12> matrix{};
    require(layoutMatrix(channelLayouts::surround51, channelLayouts::stereo, matrix) == Status::ok,
            "5.1 to stereo");
    ChannelMatrix<float> mixer;
    AudioBuffer<float> input, output;
    require(mixer.prepare({48000, 16, 6}, 2, matrix) == Status::ok &&
                input.resize(6, 16) == Status::ok && output.resize(2, 16) == Status::ok,
            "5.1 to stereo setup");
    for (auto& sample : input.block().channel(2))
        sample = 1;
    require(mixer.process(input.block(), output.block()) == Status::ok, "5.1 to stereo process");
    for (std::size_t ch = 0; ch < 2; ++ch)
        require(std::abs(output.block().channel(ch)[7] - 0.70710678f) < 1e-6f, "centre heard");
    // The default stays for channels without a position: it drops this voice.
    std::array<double, 12> plain{};
    require(defaultChannelMatrix(6, 2, plain) == Status::ok && plain[2] == 0 && plain[8] == 0,
            "defaultChannelMatrix unchanged");
}
void directions() {
    for (const auto& layout : namedLayouts()) {
        const std::string name(layout.name);
        std::vector<Vec3> all(layout.channels()), speakers;
        require(speakerDirections(layout, all) == Status::ok, name + " directions");
        for (std::size_t i = 0; i < all.size(); ++i) {
            const double length = std::hypot(all[i].x, all[i].y, all[i].z);
            if (layout.speakers[i] == Speaker::lfe) {
                require(length == 0, "LFE without direction");
                continue;
            }
            require(std::abs(length - 1) < 1e-12, name + " unit direction");
            speakers.push_back(all[i]);
        }
        const auto angle = [&](Speaker speaker) {
            const auto v = all[layout.find(speaker)];
            return std::atan2(v.y, v.x) * 180 / std::numbers::pi;
        };
        if (layout.channels() == 1)
            continue;
        require(std::abs(angle(Speaker::left) - 30) < 1e-9 &&
                    std::abs(angle(Speaker::right) + 30) < 1e-9,
                name + " front");
        if (layout.find(Speaker::surroundLeft) == layout.channels())
            continue;
        const bool backs = layout.find(Speaker::backLeft) < layout.channels();
        require(std::abs(angle(Speaker::surroundLeft) - (backs ? 90 : 110)) < 1e-9 &&
                    std::abs(angle(Speaker::surroundRight) + (backs ? 90 : 110)) < 1e-9 &&
                    (!backs || std::abs(angle(Speaker::backLeft) - 135) < 1e-9),
                name + " surrounds");
        // Each speaker of a panner built from the directions plays its own direction alone.
        VbapLayout panner;
        require(panner.prepare(speakers, false, true) == Status::ok, name + " VBAP");
        std::vector<double> gains(speakers.size());
        for (std::size_t i = 0; i < speakers.size(); ++i) {
            require(panner.gains(speakers[i], gains) == Status::ok, name + " VBAP gains");
            for (std::size_t j = 0; j < gains.size(); ++j)
                require(std::abs(gains[j] - (i == j ? 1 : 0)) < 1e-9, name + " VBAP speaker");
        }
    }
}
void weights() {
    constexpr std::array<double, 8> expected{1, 1, 1, 0, 1, 1, 1.41, 1.41};
    std::array<double, 8> weights71{};
    require(loudnessWeights(channelLayouts::surround71, weights71) == Status::ok &&
                weights71 == expected,
            "7.1 loudness");
    std::array<double, 6> weights51{};
    require(loudnessWeights(channelLayouts::surround51, weights51) == Status::ok &&
                weights51 == std::array<double, 6>{1, 1, 1, 0, 1.41, 1.41},
            "5.1 loudness");
    LoudnessMeter<float> meter;
    LoudnessConfig config;
    config.channelWeights = weights51;
    require(meter.prepare({48000, 480, 6}, config) == Status::ok, "5.1 loudness meter");
}
// Nothing in the types stops at eight channels nor at the named orders.
void customLayouts() {
    using enum Speaker;
    constexpr std::array<Speaker, 9> nine{left,      right,        centre,        lfe, backLeft,
                                          backRight, surroundLeft, surroundRight, mono};
    const ChannelLayout wide{"7.1 and a mono", nine};
    std::array<double, 18> matrix{};
    require(layoutMatrix(wide, channelLayouts::stereo, matrix) == Status::ok && matrix[8] == 1 &&
                matrix[17] == 1 && matrix[0] == 1 && matrix[1] == 0,
            "nine channels");
    constexpr std::array<Speaker, 6> film{left, centre, right, surroundLeft, surroundRight, lfe};
    std::array<double, 36> order{};
    require(layoutMatrix(channelLayouts::surround51, {"film", film}, order) == Status::ok,
            "film order");
    constexpr std::array<std::size_t, 6> source{0, 2, 1, 4, 5, 3};
    for (std::size_t out = 0; out < 6; ++out)
        for (std::size_t in = 0; in < 6; ++in)
            require(order[out * 6 + in] == (in == source[out] ? 1 : 0), "reordered channels");
}
void refusals() {
    constexpr std::array<Speaker, 2> twice{Speaker::left, Speaker::left},
        unknown{Speaker::left, Speaker{77}};
    std::array<double, 4> matrix{5, 5, 5, 5};
    std::array<Vec3, 2> directions{};
    const auto& stereo = channelLayouts::stereo;
    require(layoutMatrix({"twice", twice}, stereo, matrix) == Status::invalid_argument &&
                layoutMatrix(stereo, {"unknown", unknown}, matrix) == Status::invalid_argument &&
                layoutMatrix({"empty", {}}, stereo, matrix) == Status::invalid_argument &&
                layoutMatrix(stereo, stereo, std::span(matrix).first(3)) ==
                    Status::invalid_argument &&
                speakerDirections(channelLayouts::lcr, directions) == Status::invalid_argument &&
                loudnessWeights(channelLayouts::lcr, matrix) == Status::invalid_argument &&
                matrix == std::array<double, 4>{5, 5, 5, 5},
            "refusals");
}
} // namespace
void channelLayoutRegression() {
    names();
    conversions();
    centreIsHeard();
    directions();
    weights();
    customLayouts();
    refusals();
}
