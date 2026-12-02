"""Explicit native CyInsightLib integration validation; never used by production builds."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import platform
import shutil
import subprocess
import sys
from reporting import source_digest

ROOT = Path(__file__).resolve().parents[1]
REVISION = 'fc67532b4e4d4a848820e537b594ccb003ef3895'
REPOSITORY = 'https://github.com/MrMybal/CyInsightLib.git'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runtime', choices=['static', 'shared', 'both'], default='both')
    parser.add_argument('--cmake', type=Path)
    parser.add_argument('--offline', action='store_true', help='Require the pinned checkout already in build/cyinsight/upstream')
    args = parser.parse_args()
    cmake = args.cmake or shutil.which('cmake')
    if not cmake and sys.platform == 'win32':
        cmake = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe')
    if not cmake or not Path(cmake).is_file():
        parser.error('CMake 3.24+ required; provide --cmake PATH')
    cmake = Path(cmake).resolve()
    ctest = cmake.with_name('ctest.exe' if sys.platform == 'win32' else 'ctest')
    base = ROOT / 'build/cyinsight'
    base.mkdir(parents=True, exist_ok=True)
    logs = base / 'logs'
    logs.mkdir(exist_ok=True)
    report = {'revision': REVISION, 'repository': REPOSITORY, 'timeUtc': datetime.now(timezone.utc).isoformat(),
              'system': platform.platform(), 'architecture': platform.machine(),
              'cpu': platform.processor(), 'sourceSha256': source_digest(),
              'validationScriptSha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              'validationCMakeSha256': {path.relative_to(ROOT).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
                                        for path in (ROOT / 'tests/cyinsight').rglob('CMakeLists.txt')},
              'status': 'running', 'checks': {}}
    if sys.platform == 'win32':
        import winreg
        try:
            with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'HARDWARE\DESCRIPTION\System\CentralProcessor\0') as key:
                report['cpu'] = winreg.QueryValueEx(key, 'ProcessorNameString')[0].strip()
        except OSError:
            pass

    def run(label, command, cwd=ROOT, timeout=600):
        print(label, flush=True)
        result = subprocess.run([str(value) for value in command], cwd=cwd,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                encoding='utf-8', errors='replace', timeout=timeout)
        (logs / (label + '.log')).write_text(result.stdout, encoding='utf-8')
        report['checks'][label] = {'exitCode': result.returncode}
        if result.returncode:
            raise RuntimeError(label + ': ' + result.stdout[-5000:])
        return result.stdout

    def configure(label, source, binary, options):
        command = [cmake, '-S', source, '-B', binary]
        if sys.platform == 'win32':
            command += ['-G', 'Visual Studio 17 2022', '-A', 'x64']
        command += ['-DCMAKE_BUILD_TYPE=Release', *options]
        run(label, command)

    def build(label, binary):
        run(label, [cmake, '--build', binary, '--config', 'Release', '--parallel', '6'])

    def test(label, binary):
        run(label, [ctest, '--test-dir', binary, '-C', 'Release', '--output-on-failure'])

    def deploy(prefix, binary):
        executable_dir = binary / ('Release' if sys.platform == 'win32' else '')
        dll = prefix / 'bin/CyInsightLib.dll'
        if dll.is_file():
            shutil.copy2(dll, executable_dir / dll.name)
        return executable_dir

    def symbols(label, binary, enabled):
        if sys.platform != 'win32':
            return  # Do not claim a binary import audit on untested platforms.
        toolsets = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC')
        dumpbins = sorted(toolsets.glob('*/bin/Hostx64/x64/dumpbin.exe'))
        if not dumpbins:
            raise RuntimeError('dumpbin required for the Windows binary audit')
        for library in ['CyDSP', 'CyDSPStretch']:
            text = run(label + '-' + library, [dumpbins[-1], '/symbols', binary / 'cydsp/Release' / (library + '.lib')])
            references = [line for line in text.splitlines() if 'UNDEF' in line and '@cyi@@' in line]
            if bool(references) != enabled:
                raise RuntimeError(library + ': unexpected CyInsightLib runtime references')
            report['checks'][label + '-' + library]['runtimeReferences'] = len(references)
        return dumpbins[-1]

    try:
        report['cmake'] = run('cmake-version', [cmake, '--version']).splitlines()[0]
        source = base / 'upstream'
        if not source.exists():
            if args.offline:
                raise RuntimeError('--offline requires the pinned checkout in ' + str(source))
            run('clone', ['git', 'clone', '--no-checkout', REPOSITORY, source])
            run('checkout', ['git', '-c', 'safe.directory=' + source.as_posix(), '-C', source, 'checkout', '--detach', REVISION])
        git = ['git', '-c', 'safe.directory=' + source.as_posix(), '-C', source]
        revision = run('revision', [*git, 'rev-parse', 'HEAD']).strip()
        if revision != REVISION or run('upstream-clean', [*git, 'status', '--porcelain']).strip():
            raise RuntimeError('Expected an unmodified pinned checkout; existing sources were left untouched')
        report['upstreamLicenseSha256'] = hashlib.sha256((source / 'LICENSE').read_bytes()).hexdigest()
        run('source-policy', [sys.executable, ROOT / 'scripts/verify_sources.py'])
        modes = ['static', 'shared'] if args.runtime == 'both' else [args.runtime]
        hashes = {}
        for mode in modes:
            prefix = base / ('install-' + mode)
            runtime = base / ('runtime-' + mode)
            configure('runtime-' + mode + '-configure', source, runtime,
                      ['-DBUILD_SHARED_LIBS=' + ('ON' if mode == 'shared' else 'OFF'),
                       '-DCYINSIGHTLIB_ENABLED=ON', '-DCYINSIGHTLIB_BUILD_TESTS=ON',
                       '-DCYINSIGHTLIB_BUILD_EXAMPLE=OFF', '-DCYINSIGHTLIB_BUILD_BENCHMARK=OFF',
                       '-DCYINSIGHTLIB_INSTALL=ON', '-DCMAKE_INSTALL_PREFIX=' + prefix.as_posix()])
            build('runtime-' + mode + '-build', runtime)
            test('runtime-' + mode + '-tests', runtime)
            run('runtime-' + mode + '-install', [cmake, '--install', runtime, '--config', 'Release'])
            binary = base / ('on-' + mode)
            installed = base / ('cydsp-install-' + mode)
            configure('on-' + mode + '-configure', ROOT / 'tests/cyinsight', binary,
                      ['-DCMAKE_PREFIX_PATH=' + prefix.as_posix(), '-DCYDSP_INSIGHT_TRACE=ON',
                       '-DCYDSP_BUILD_TESTS=ON', '-DCYDSP_COMPILE_CHECKS=OFF',
                       '-DCYDSP_BUILD_MEASUREMENTS=OFF', '-DCMAKE_INSTALL_PREFIX=' + installed.as_posix()])
            build('on-' + mode + '-build', binary)
            executable_dir = deploy(prefix, binary)
            deploy(prefix, binary / 'cydsp')
            test('on-' + mode + '-tests', binary)
            executable = executable_dir / ('cydsp_insight_integration.exe' if sys.platform == 'win32' else 'cydsp_insight_integration')
            # CTest already ran the host; capture its JSON without repeating processing.
            test_log = (binary / 'Testing/Temporary/LastTest.log').read_text(encoding='utf-8')
            timing = next(json.loads(line) for line in test_log.splitlines() if line.startswith('{"enabled":'))
            report['checks']['on-' + mode + '-tests']['integration'] = timing
            hashes['on-' + mode] = hashlib.sha256((binary / 'samples.bin').read_bytes()).hexdigest()
            dumpbin = symbols('on-' + mode + '-symbols', binary, True)
            if sys.platform == 'win32' and mode == 'shared':
                dependencies = run('shared-runtime-import', [dumpbin, '/dependents', executable])
                if dependencies.lower().count('cyinsightlib.dll') != 1:
                    raise RuntimeError('Expected exactly one shared runtime DLL import')
                modules = base / 'upstream-modules'
                configure('modules-configure', source / 'examples/multi_module', modules,
                          ['-DCMAKE_PREFIX_PATH=' + prefix.as_posix(), '-DMULTIMODULE_TRACE=ON'])
                build('modules-build', modules)
                test('modules-tests', modules)
                modules_off = base / 'upstream-modules-off'
                configure('modules-off-configure', source / 'examples/multi_module', modules_off,
                          ['-DCMAKE_PREFIX_PATH=' + prefix.as_posix(), '-DMULTIMODULE_TRACE=OFF'])
                build('modules-off-build', modules_off)
                test('modules-off-tests', modules_off)
                for module in ['MultiModule.exe', 'ModuleA.dll', 'ModuleB.dll']:
                    imports = run('modules-off-import-' + module, [dumpbin, '/dependents', modules_off / 'Release' / module])
                    if 'cyinsightlib' in imports.lower():
                        raise RuntimeError('Disabled module still imports the tracing runtime: ' + module)
            run('on-' + mode + '-install', [cmake, '--install', binary, '--config', 'Release'])
            consumer = base / ('consumer-' + mode)
            configure('consumer-' + mode + '-configure', ROOT / 'tests/cyinsight', consumer,
                      ['-DCYDSP_INSIGHT_INSTALLED=ON', '-DCYDSP_INSIGHT_TRACE=ON',
                       '-DCMAKE_PREFIX_PATH=' + installed.as_posix() + ';' + prefix.as_posix()])
            build('consumer-' + mode + '-build', consumer)
            deploy(prefix, consumer)
            test('consumer-' + mode + '-tests', consumer)
            hashes['consumer-' + mode] = hashlib.sha256((consumer / 'samples.bin').read_bytes()).hexdigest()
            minimal = base / ('minimal-' + mode)
            configure('minimal-' + mode + '-configure', ROOT / 'tests/cyinsight/package', minimal,
                      ['-DCMAKE_PREFIX_PATH=' + installed.as_posix() + ';' + prefix.as_posix()])
            build('minimal-' + mode + '-build', minimal)
            deploy(prefix, minimal)
            test('minimal-' + mode + '-tests', minimal)

        prefix = base / ('install-' + modes[0])
        disabled = base / 'off'
        installed_off = base / 'cydsp-install-off'
        configure('off-configure', ROOT / 'tests/cyinsight', disabled,
                  ['-DCMAKE_PREFIX_PATH=' + prefix.as_posix(), '-DCYDSP_INSIGHT_TRACE=OFF',
                   '-DCYDSP_BUILD_TESTS=ON', '-DCYDSP_COMPILE_CHECKS=OFF', '-DCYDSP_BUILD_MEASUREMENTS=OFF',
                   '-DCMAKE_INSTALL_PREFIX=' + installed_off.as_posix()])
        build('off-build', disabled)
        test('off-tests', disabled)
        test_log = (disabled / 'Testing/Temporary/LastTest.log').read_text(encoding='utf-8')
        report['checks']['off-tests']['integration'] = next(json.loads(line) for line in test_log.splitlines() if line.startswith('{"enabled":'))
        hashes['off'] = hashlib.sha256((disabled / 'samples.bin').read_bytes()).hexdigest()
        symbols('off-symbols', disabled, False)
        run('off-install', [cmake, '--install', disabled, '--config', 'Release'])
        minimal = base / 'minimal-off'
        configure('minimal-off-configure', ROOT / 'tests/cyinsight/package', minimal,
                  ['-DCMAKE_PREFIX_PATH=' + installed_off.as_posix(), '-DCMAKE_DISABLE_FIND_PACKAGE_CyInsightLib=TRUE'])
        build('minimal-off-build', minimal)
        test('minimal-off-tests', minimal)
        # A normal configuration neither finds nor builds the private dependency.
        production = base / 'production'
        configure('production-configure', ROOT, production,
                  ['-DCYDSP_ENABLE_INSIGHT=OFF', '-DCYDSP_BUILD_TESTS=OFF', '-DCYDSP_BUILD_MEASUREMENTS=OFF',
                   '-DCYDSP_COMPILE_CHECKS=OFF', '-DCMAKE_DISABLE_FIND_PACKAGE_CyInsightLib=TRUE'])
        if len(set(hashes.values())) != 1:
            raise RuntimeError('ON/OFF/installed audio differs byte for byte: ' + str(hashes))
        report['audioSha256'] = hashes
        report['status'] = 'passed'
    except Exception as error:
        report['status'] = 'failed'
        report['error'] = str(error)
    finally:
        destination = base / 'report.json'
        destination.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    if report['status'] != 'passed':
        raise SystemExit(report['error'])
    print('PASS: CyInsightLib integration; identical ON/OFF/installed audio; report: ' + str(destination))


if __name__ == '__main__':
    main()
