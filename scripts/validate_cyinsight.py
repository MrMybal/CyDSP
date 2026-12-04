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
REVISION = 'bc844721f2c1be0d037cc506be4f7d0d921329a4'  # Published v0.1.1
REPOSITORY = 'https://github.com/MrMybal/CyInsightLib.git'


def upstream_files(git):
    names = subprocess.check_output([*git, 'ls-files', '-z', '--cached', '--others', '--exclude-standard'])
    return sorted(set(names.decode('utf-8').split('\0')) - {''})


def upstream_digest(source, git=None, names=None):
    """Include tracked edits and nonignored additions, without changing the source tree."""
    names = upstream_files(git) if names is None else names
    digest = hashlib.sha256()
    count = 0
    for name in names:
        path = source / name
        if not path.resolve().is_relative_to(source):
            raise RuntimeError('Upstream input escapes the selected source directory: ' + name)
        digest.update(name.encode('utf-8') + b'\0')
        digest.update(path.read_bytes() if path.is_file() else b'<deleted>')
        digest.update(b'\0')
        count += 1
    if not count:
        raise RuntimeError('No upstream source files found')
    return {'sha256': digest.hexdigest(), 'files': count}


def local_snapshot(origin, git, destination):
    """Freeze a coherent working tree while its owner continues local development."""
    destination.mkdir(parents=True, exist_ok=True)
    snapshot_root = destination.resolve()
    if not snapshot_root.is_relative_to(ROOT / 'build'):
        raise RuntimeError('Snapshot directory must stay inside project build storage')
    for _ in range(3):
        revision = subprocess.check_output([*git, 'rev-parse', 'HEAD'], text=True).strip()
        status = subprocess.check_output([*git, 'status', '--porcelain'], text=True).strip()
        names = upstream_files(git)
        before = upstream_digest(origin, names=names)
        for path in destination.rglob('*'):
            if path.is_file() and path.relative_to(destination).as_posix() not in names:
                if not path.resolve().is_relative_to(snapshot_root):
                    raise RuntimeError('Snapshot output escapes build storage')
                path.unlink()
        for name in names:
            source, target = origin / name, destination / name
            if not source.resolve().is_relative_to(origin) or not target.resolve().is_relative_to(snapshot_root):
                raise RuntimeError('Snapshot input/output escapes the selected directory')
            if source.is_file():
                target.parent.mkdir(parents=True, exist_ok=True)
                if not target.is_file() or source.read_bytes() != target.read_bytes():
                    shutil.copyfile(source, target)
            elif target.is_file():
                target.unlink()
        if (upstream_digest(origin, git) == before and upstream_digest(destination, names=names) == before and
                subprocess.check_output([*git, 'rev-parse', 'HEAD'], text=True).strip() == revision and
                subprocess.check_output([*git, 'status', '--porcelain'], text=True).strip() == status):
            return revision, status, before, names
    raise RuntimeError('Local sources changed while copying the snapshot; retry once editing settles')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runtime', choices=['static', 'shared', 'both'], default='both')
    parser.add_argument('--cmake', type=Path)
    parser.add_argument('--source-dir', type=Path, help='Use this local Git working tree, including unpublished edits; no clone or checkout')
    parser.add_argument('--offline', action='store_true', help='Require the pinned checkout already in build/cyinsight/upstream')
    args = parser.parse_args()
    local_source = args.source_dir.resolve(strict=True) if args.source_dir else None
    if local_source and not all((local_source / name).is_file() for name in
                                ['CMakeLists.txt', 'LICENSE', 'include/CyInsightLib/Macros.hpp']):
        parser.error('--source-dir must contain the CyInsightLib sources')
    cmake = args.cmake or shutil.which('cmake')
    if not cmake and sys.platform == 'win32':
        cmake = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe')
    if not cmake or not Path(cmake).is_file():
        parser.error('CMake 3.24+ required; provide --cmake PATH')
    cmake = Path(cmake).resolve()
    ctest = cmake.with_name('ctest.exe' if sys.platform == 'win32' else 'ctest')
    base = ROOT / ('build/cyinsight-local' if local_source else 'build/cyinsight')
    base.mkdir(parents=True, exist_ok=True)
    logs = base / 'logs'
    logs.mkdir(exist_ok=True)
    report = {'revision': None, 'repository': REPOSITORY, 'sourceMode': 'local' if local_source else 'pinned',
              'timeUtc': datetime.now(timezone.utc).isoformat(),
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
        cache = binary / 'CMakeCache.txt'
        # Upstream installation tests own nested CMake builds. Their caches must
        # also stop referencing a previous source location after a snapshot move.
        for nested in binary.rglob('CMakeCache.txt'):
            if nested == cache:
                continue
            nested_home = next((line.split('=', 1)[1] for line in nested.read_text(encoding='utf-8').splitlines()
                                if line.startswith('CMAKE_HOME_DIRECTORY:INTERNAL=')), None)
            if nested_home and not Path(nested_home).resolve().is_relative_to(Path(source).resolve()):
                if not nested.resolve().is_relative_to(ROOT / 'build'):
                    raise RuntimeError('Nested build cache escapes project build storage')
                nested.unlink()
        if cache.is_file():
            home = next((line.split('=', 1)[1] for line in cache.read_text(encoding='utf-8').splitlines()
                         if line.startswith('CMAKE_HOME_DIRECTORY:INTERNAL=')), None)
            if home and Path(home).resolve() != Path(source).resolve():
                command.insert(1, '--fresh')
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
        source = local_source or base / 'upstream'
        if not source.exists():
            if args.offline:
                raise RuntimeError('--offline requires the pinned checkout in ' + str(source))
            run('clone', ['git', 'clone', '--no-checkout', REPOSITORY, source])
            run('checkout', ['git', '-c', 'safe.directory=' + source.as_posix(), '-C', source, 'checkout', '--detach', REVISION])
        git = ['git', '-c', 'safe.directory=' + source.as_posix(), '-C', source]
        revision = run('revision', [*git, 'rev-parse', 'HEAD']).strip()
        working_tree = run('upstream-status', [*git, 'status', '--porcelain']).strip()
        if not local_source:
            if working_tree:
                raise RuntimeError('Pinned checkout has local edits; existing sources were left untouched')
            if revision != REVISION:
                if not source.resolve().is_relative_to(ROOT / 'build'):
                    raise RuntimeError('Managed checkout must stay inside project build storage')
                available = subprocess.run([*git, 'cat-file', '-e', REVISION + '^{commit}'],
                                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                if available.returncode:
                    if args.offline:
                        raise RuntimeError('Pinned revision is not cached; rerun without --offline')
                    run('fetch-pinned', [*git, 'fetch', REPOSITORY, REVISION])
                run('checkout-pinned', [*git, 'checkout', '--detach', REVISION])
                revision = run('pinned-revision', [*git, 'rev-parse', 'HEAD']).strip()
        report.update(revision=revision, sourcePath=source.as_posix(), upstreamWorkingTree=working_tree)
        report['upstreamInputs'] = upstream_digest(source, git)
        origin = source
        input_names = upstream_files(git)
        if local_source:
            source = base / 'source'
            revision, working_tree, inputs, input_names = local_snapshot(origin, git, source)
            report.update(revision=revision, upstreamWorkingTree=working_tree, upstreamInputs=inputs)
        report['buildSourcePath'] = source.as_posix()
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
                       '-DCYINSIGHTLIB_BUILD_EXAMPLE=ON',
                       '-DCYINSIGHTLIB_BUILD_BENCHMARK=OFF',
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
        if upstream_digest(source, names=input_names) != report['upstreamInputs']:
            raise RuntimeError('Tested source files changed during validation')
        final_revision = run('upstream-final-revision', [*git, 'rev-parse', 'HEAD']).strip()
        final_status = run('upstream-final-status', [*git, 'status', '--porcelain']).strip()
        changed = (upstream_digest(origin, git) != report['upstreamInputs'] or
                   final_revision != revision or final_status != working_tree)
        report.update(upstreamChangedAfterSnapshot=changed, upstreamFinalRevision=final_revision)
        if changed and not local_source:
            raise RuntimeError('Pinned upstream changed during validation')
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
