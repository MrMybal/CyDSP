"""Opt-in install check of the sample-level primitives with an independent native consumer.

Builds the production static library, installs it, then compiles the reference voice against
the installed headers only, once with default options and once with fast floating point.
A third program has the installed headers but not the library: the primitives and their
preparation must be complete without it.
"""
from datetime import datetime, timezone
import json
from pathlib import Path
import shutil
import subprocess
from reporting import source_digest
ROOT=Path(__file__).resolve().parents[1]
CMAKE=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe')
folder=ROOT/'build/primitives-package'
production=folder/'production';prefix=folder/'install';consumer=folder/'consumer'
report={'sourceSha256':source_digest(),'timeUtc':datetime.now(timezone.utc).isoformat(),'status':'running','productionTestsEnabled':False}
def run(name,command):
    result=subprocess.run(list(map(str,command)),cwd=ROOT,capture_output=True,text=True,timeout=600)
    (folder/(name+'.log')).write_text(result.stdout+result.stderr,encoding='utf-8')
    if result.returncode:raise RuntimeError(name+' failed: '+(result.stdout+result.stderr)[-4000:])
    return result.stdout
LISTS="""cmake_minimum_required(VERSION 3.24)
project(CyDSPPrimitivesConsumer LANGUAGES CXX)
find_package(CyDSP 0.7 CONFIG REQUIRED)
add_executable(consumer main.cpp ReferenceVoice.cpp)
target_link_libraries(consumer PRIVATE CyDSP::CyDSP)
add_executable(consumer_fast main.cpp ReferenceVoice.cpp)
target_link_libraries(consumer_fast PRIVATE CyDSP::CyDSP)
add_executable(header_only tests/HeaderOnlyClient.cpp)
target_compile_features(header_only PRIVATE cxx_std_20)
target_include_directories(header_only PRIVATE ${CYDSP_INSTALLED_HEADERS})
if(MSVC)
    target_compile_options(consumer_fast PRIVATE /fp:fast /arch:AVX2)
else()
    target_compile_options(consumer_fast PRIVATE -ffast-math)
endif()
"""
MAIN=r"""#include "ReferenceVoice.h"
#include <cydsp/CyDSP.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>
namespace cydsp::examples { Status referenceVoiceExample(); }
using namespace cydsp;
// The header arithmetic is compiled here, with the options of this program; Biquad::process
// comes from the installed library. Prints the largest difference between the two.
template <class T> int compare(const char* name) {
    BiquadCoefficients design;
    PreparedBiquad<T> prepared;
    Biquad<T> block;
    if (designBiquad(BiquadType::lowPass, 48000, 1200, 4, design) != Status::ok ||
        prepared.setCoefficients(design) != Status::ok || block.prepare({48000, 512, 1}) != Status::ok ||
        block.setCoefficients(design) != Status::ok)
        return 1;
    AudioBuffer<T> audio;
    if (audio.resize(1, 512) != Status::ok)
        return 1;
    BiquadCell<T> cell;
    double phase = 0, difference = 0, peak = 0;
    std::vector<T> expected(512);
    for (int pass = 0; pass < 100; ++pass) {
        const auto samples = audio.block().channel(0);
        for (std::size_t i = 0; i < 512; ++i) {
            samples[i] = static_cast<T>(sawAtPhase(phase, 110. / 48000));
            phase = wrapPhase(phase + 110. / 48000);
            expected[i] = cell.next(prepared, samples[i]);
        }
        if (block.process(audio.block(), audio.block()) != Status::ok)
            return 1;
        for (std::size_t i = 0; i < 512; ++i) {
            difference = std::max(difference, std::abs(double(samples[i]) - double(expected[i])));
            peak = std::max(peak, std::abs(double(expected[i])));
        }
    }
    std::cout << name << " cell against library block: " << difference << " for a peak of " << peak << "\n";
    return difference <= 1e-4 * peak ? 0 : 1;
}
int main() {
    if (examples::referenceVoiceExample() != Status::ok)
        return 1;
    if (compare<float>("float") || compare<double>("double"))
        return 2;
    std::cout << "PASS installed sample primitives\n";
}
"""
try:
    if consumer.exists():shutil.rmtree(consumer)
    consumer.mkdir(parents=True)
    run('configure',[CMAKE,'-S',ROOT,'-B',production,'-G','Visual Studio 17 2022','-A','x64','-DCYDSP_BUILD_TESTS=OFF','-DCYDSP_BUILD_MEASUREMENTS=OFF','-DCYDSP_COMPILE_CHECKS=OFF','-DCMAKE_INSTALL_PREFIX='+str(prefix)])
    run('build',[CMAKE,'--build',production,'--config','Release','--parallel','8'])
    assert not list(production.rglob('cydsp_*.exe')),'production build produced a program'
    if prefix.exists():shutil.rmtree(prefix)
    run('install',[CMAKE,'--install',production,'--config','Release'])
    for name in ('ReferenceVoice.h','ReferenceVoice.cpp'):shutil.copyfile(ROOT/'examples'/name,consumer/name)
    for name in ('examples/ReferenceVoice.h','tests/HeaderOnlyClient.cpp'):
        (consumer/name).parent.mkdir(exist_ok=True)
        shutil.copyfile(ROOT/name,consumer/name)
    (consumer/'CMakeLists.txt').write_text(LISTS,encoding='utf-8',newline='\n')
    (consumer/'main.cpp').write_text(MAIN,encoding='utf-8',newline='\n')
    run('consumer-configure',[CMAKE,'-S',consumer,'-B',consumer/'build','-G','Visual Studio 17 2022','-A','x64','-DCMAKE_PREFIX_PATH='+str(prefix),'-DCYDSP_INSTALLED_HEADERS='+(prefix/'include').as_posix()])
    run('consumer-build',[CMAKE,'--build',consumer/'build','--config','Release','--parallel','4'])
    for name in ('consumer','consumer_fast','header_only'):
        report[name]=run(name,[consumer/'build/Release'/(name+'.exe')]).splitlines()
        print(name,*report[name],sep='\n  ')
    report['status']='passed'
except Exception as error:report.update(status='failed',error=str(error))
(ROOT/'build/primitives-install-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
if report['status']!='passed':raise SystemExit(report['error'])
print('PASS: production static install + sample primitives consumer')
